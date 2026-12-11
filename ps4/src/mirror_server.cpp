#include "mirror_server.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <set>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#include "../third_party/stb_image.h"

namespace psshare {

namespace {

// Alle offenen Client-Sockets, damit stop() sie schliessen kann.
std::mutex gClientsMutex;
std::condition_variable gClientsCv;
std::set<int> gClientFds;

bool readExact(int fd, void* buf, size_t len) {
    auto* p = static_cast<uint8_t*>(buf);
    while (len > 0) {
        ssize_t n = recv(fd, p, len, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        p += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

bool writeAll(int fd, const void* buf, size_t len) {
    const auto* p = static_cast<const uint8_t*>(buf);
    while (len > 0) {
        ssize_t n = send(fd, p, len, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        p += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

void configureClientSocket(int fd) {
    // Kommen 8 Sekunden lang keine Daten (auch kein Keepalive), gilt der
    // Client als weg.
    struct timeval tv;
    tv.tv_sec = 8;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#ifdef SO_NOSIGPIPE
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
    // Kleiner Empfangspuffer = weniger veraltete Bilder in der Leitung.
    int rcvbuf = 512 * 1024;
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
}

}  // namespace

MirrorServer::MirrorServer() = default;

MirrorServer::~MirrorServer() { stop(); }

bool MirrorServer::start(uint16_t port) {
    if (running_) return true;

    listenFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ < 0) {
        printf("[psshare] socket() fehlgeschlagen: %s\n", strerror(errno));
        return false;
    }
    int one = 1;
    setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listenFd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0) {
        printf("[psshare] bind() auf Port %u fehlgeschlagen: %s\n", port, strerror(errno));
        close(listenFd_);
        listenFd_ = -1;
        return false;
    }
    if (listen(listenFd_, 64) != 0) {
        printf("[psshare] listen() fehlgeschlagen: %s\n", strerror(errno));
        close(listenFd_);
        listenFd_ = -1;
        return false;
    }

    running_ = true;
    acceptThread_ = std::thread(&MirrorServer::acceptLoop, this);
    decodeThread_ = std::thread(&MirrorServer::decodeLoop, this);
    relayThread_ = std::thread(&MirrorServer::relayLoop, this);
    printf("[psshare] Server lauscht auf Port %u\n", port);
    return true;
}

void MirrorServer::stop() {
    if (!running_.exchange(false)) return;

    if (listenFd_ >= 0) {
        shutdown(listenFd_, SHUT_RDWR);
        close(listenFd_);
        listenFd_ = -1;
    }
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        if (relayFd_ >= 0) shutdown(relayFd_, SHUT_RDWR);
    }
    relayCv_.notify_all();
    if (relayThread_.joinable()) relayThread_.join();
    {
        std::unique_lock<std::mutex> lock(gClientsMutex);
        for (int fd : gClientFds) shutdown(fd, SHUT_RDWR);
        gClientsCv.wait_for(lock, std::chrono::seconds(10), [] { return gClientFds.empty(); });
    }
    jpegCv_.notify_all();
    if (acceptThread_.joinable()) acceptThread_.join();
    if (decodeThread_.joinable()) decodeThread_.join();
}

void MirrorServer::acceptLoop() {
    while (running_) {
        struct sockaddr_in caddr;
        socklen_t clen = sizeof(caddr);
        int fd = accept(listenFd_, reinterpret_cast<struct sockaddr*>(&caddr), &clen);
        if (fd < 0) {
            if (!running_) break;
            if (errno == EINTR || errno == ECONNABORTED) continue;
            printf("[psshare] accept() fehlgeschlagen: %s\n", strerror(errno));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        char ip[INET_ADDRSTRLEN] = {0};
        inet_ntop(AF_INET, &caddr.sin_addr, ip, sizeof(ip));

        {
            std::lock_guard<std::mutex> lock(gClientsMutex);
            gClientFds.insert(fd);
        }
        std::thread(&MirrorServer::clientLoop, this, fd, std::string(ip), false).detach();
    }
}

void MirrorServer::clientLoop(int fd, std::string addr, bool remote) {
    configureClientSocket(fd);
    uint64_t myId = 0;

    bool helloOk;
    {
        std::lock_guard<std::mutex> lock(sendMutex_);
        helloOk = writeAll(fd, kHello, sizeof(kHello) - 1);
    }
    if (helloOk && sendControl(fd)) {
        std::vector<uint8_t> buf;
        for (;;) {
            uint8_t header[8];
            if (!readExact(fd, header, sizeof(header))) break;
            if (memcmp(header, "PSMF", 4) != 0) {
                printf("[psshare] %s: ungueltiges Paket, trenne\n", addr.c_str());
                break;
            }
            uint32_t len = (uint32_t(header[4]) << 24) | (uint32_t(header[5]) << 16) |
                           (uint32_t(header[6]) << 8) | uint32_t(header[7]);
            if (len > kMaxFrameBytes) {
                printf("[psshare] %s: Bild zu gross (%u Bytes), trenne\n", addr.c_str(), len);
                break;
            }

            // Erstes gueltiges Paket: dieser Client wird der aktive Client und
            // verdraengt einen eventuell vorhandenen alten.
            if (myId == 0) {
                std::lock_guard<std::mutex> lock(clientMutex_);
                if (activeFd_ >= 0) shutdown(activeFd_, SHUT_RDWR);
                myId = nextId_++;
                activeId_ = myId;
                activeFd_ = fd;
                activeAddr_ = addr;
                activeRemote_ = remote;
                statusGen_++;
                printf("[psshare] Client verbunden: %s\n", addr.c_str());
            }

            if (len == 0) continue;  // Keepalive

            buf.resize(len);
            if (!readExact(fd, buf.data(), len)) break;
            bytesReceived_ += len + 8;

            {
                std::lock_guard<std::mutex> lock(clientMutex_);
                if (activeId_ != myId) break;  // wurde verdraengt
            }
            framesReceived_++;
            submitJpeg(std::move(buf));
            buf = std::vector<uint8_t>();
        }
    }

    if (myId != 0) {
        std::lock_guard<std::mutex> lock(clientMutex_);
        if (activeId_ == myId) {
            activeId_ = 0;
            activeFd_ = -1;
            activeAddr_.clear();
            statusGen_++;
            printf("[psshare] Client getrennt: %s\n", addr.c_str());
        }
    }

    close(fd);
    {
        std::lock_guard<std::mutex> lock(gClientsMutex);
        gClientFds.erase(fd);
    }
    gClientsCv.notify_all();
}

void MirrorServer::submitJpeg(std::vector<uint8_t>&& jpeg) {
    {
        std::lock_guard<std::mutex> lock(jpegMutex_);
        pendingJpeg_ = std::move(jpeg);  // aelteres, noch nicht dekodiertes Bild verwerfen
        hasPending_ = true;
    }
    jpegCv_.notify_one();
}

void MirrorServer::decodeLoop() {
    std::vector<uint8_t> jpeg;
    uint64_t seq = 0;

    while (running_) {
        {
            std::unique_lock<std::mutex> lock(jpegMutex_);
            jpegCv_.wait(lock, [this] { return hasPending_ || !running_; });
            if (!running_) break;
            jpeg.swap(pendingJpeg_);
            hasPending_ = false;
        }

        int w = 0, h = 0, comp = 0;
        uint8_t* pixels = stbi_load_from_memory(jpeg.data(), static_cast<int>(jpeg.size()), &w, &h, &comp, 3);
        if (!pixels || w <= 0 || h <= 0) {
            if (pixels) stbi_image_free(pixels);
            decodeErrors_++;
            continue;
        }

        auto frame = std::make_shared<Frame>();
        frame->width = w;
        frame->height = h;
        frame->seq = ++seq;
        frame->rgb.assign(pixels, pixels + size_t(w) * size_t(h) * 3);
        stbi_image_free(pixels);

        {
            std::lock_guard<std::mutex> lock(frameMutex_);
            latest_ = std::move(frame);
        }
        framesDecoded_++;
    }
}

// ---------------------------------------------------------------------------
// Aufloesungswunsch

bool MirrorServer::sendControl(int fd) {
    int w, h;
    {
        std::lock_guard<std::mutex> lock(clientMutex_);
        w = limitW_;
        h = limitH_;
    }
    char line[64];
    int n = snprintf(line, sizeof(line), "RES %d %d\n", w, h);
    std::lock_guard<std::mutex> lock(sendMutex_);
    return writeAll(fd, line, size_t(n));
}

void MirrorServer::setStreamLimit(int width, int height) {
    int fd;
    {
        std::lock_guard<std::mutex> lock(clientMutex_);
        if (limitW_ == width && limitH_ == height) return;
        limitW_ = width;
        limitH_ = height;
        fd = activeFd_;
    }
    if (fd >= 0) sendControl(fd);
}

// ---------------------------------------------------------------------------
// Relay (Fernverbindung)

void MirrorServer::setRelay(const std::string& host, uint16_t port, const std::string& code) {
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        if (host == relayHost_ && port == relayPort_ && code == relayCode_) return;
        relayHost_ = host;
        relayPort_ = port;
        relayCode_ = code;
        relayConfigGen_++;
        if (relayFd_ >= 0) shutdown(relayFd_, SHUT_RDWR);
        if (host.empty()) {
            relayState_ = RelayState::Off;
            relayMessage_.clear();
        }
    }
    statusGen_++;
    relayCv_.notify_all();
}

void MirrorServer::setRelayStatus(RelayState state, const std::string& msg) {
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        relayState_ = state;
        relayMessage_ = msg;
    }
    statusGen_++;
}

int MirrorServer::connectRelay(const std::string& host, uint16_t port, std::string* error) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        uint32_t ip = 0;
        if (!resolver_ || !resolver_(host, &ip)) {
            *error = "Adresse \"" + host + "\" nicht gefunden";
            return -1;
        }
        addr.sin_addr.s_addr = ip;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        *error = "Kein Socket verfuegbar";
        return -1;
    }
    struct timeval tv;
    tv.tv_sec = 6;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    if (connect(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0) {
        *error = "Relay nicht erreichbar (" + host + ":" + std::to_string(port) + ")";
        close(fd);
        return -1;
    }
    // Relay schickt alle 20 s PING – 45 s ohne Daten = Verbindung tot.
    tv.tv_sec = 45;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    return fd;
}

static bool readLine(int fd, std::string* out) {
    out->clear();
    for (;;) {
        char c;
        ssize_t n = recv(fd, &c, 1, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        if (c == '\n') return true;
        if (out->size() > 200) return false;
        *out += c;
    }
}

void MirrorServer::relayLoop() {
    while (running_) {
        std::string host, code;
        uint16_t port;
        uint64_t gen;
        {
            std::unique_lock<std::mutex> lock(relayMutex_);
            relayCv_.wait(lock, [&] { return !running_ || !relayHost_.empty(); });
            if (!running_) break;
            host = relayHost_;
            port = relayPort_;
            code = relayCode_;
            gen = relayConfigGen_;
        }

        setRelayStatus(RelayState::Connecting, "Verbinde mit " + host + " ...");
        std::string err;
        int fd = connectRelay(host, port, &err);
        bool retrySoon = false;
        if (fd >= 0) {
            {
                std::lock_guard<std::mutex> lock(relayMutex_);
                if (gen != relayConfigGen_ || !running_) {
                    close(fd);
                    continue;  // Konfiguration hat sich inzwischen geaendert
                }
                relayFd_ = fd;
            }
            std::string hello = "PSRELAY HOST " + code + "\n";
            bool handedOff = false;
            if (writeAll(fd, hello.data(), hello.size())) {
                std::string line;
                while (readLine(fd, &line)) {
                    if (line == "OK") {
                        setRelayStatus(RelayState::Waiting, "Bereit unter Code " + code);
                    } else if (line == "PING") {
                        continue;
                    } else if (line == "GO") {
                        handedOff = true;
                        break;
                    } else if (line.compare(0, 4, "ERR ") == 0) {
                        err = "Relay meldet Fehler: " + line.substr(4);
                        break;
                    }
                }
            }
            {
                std::lock_guard<std::mutex> lock(relayMutex_);
                relayFd_ = -1;
            }
            if (handedOff) {
                {
                    std::lock_guard<std::mutex> lock(gClientsMutex);
                    gClientFds.insert(fd);
                }
                std::thread(&MirrorServer::clientLoop, this, fd, std::string("Fernverbindung"), true).detach();
                retrySoon = true;  // sofort wieder beim Relay anmelden
            } else {
                close(fd);
                if (err.empty()) err = "Verbindung zum Relay verloren";
            }
        }
        if (!running_) break;
        if (retrySoon) continue;

        bool changed;
        {
            std::lock_guard<std::mutex> lock(relayMutex_);
            changed = gen != relayConfigGen_;
        }
        if (changed) continue;
        setRelayStatus(RelayState::Error, err + " - neuer Versuch gleich");
        std::unique_lock<std::mutex> lock(relayMutex_);
        relayCv_.wait_for(lock, std::chrono::seconds(5), [&] { return !running_ || gen != relayConfigGen_; });
    }
}

std::shared_ptr<const Frame> MirrorServer::latestFrame() const {
    std::lock_guard<std::mutex> lock(frameMutex_);
    return latest_;
}

ServerStatus MirrorServer::status() const {
    ServerStatus s;
    {
        std::lock_guard<std::mutex> lock(clientMutex_);
        s.clientConnected = activeId_ != 0;
        s.clientAddress = activeAddr_;
        s.clientIsRemote = activeRemote_;
    }
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        s.relayState = relayState_;
        s.relayMessage = relayMessage_;
    }
    s.bytesReceived = bytesReceived_.load();
    s.framesReceived = framesReceived_.load();
    s.framesDecoded = framesDecoded_.load();
    s.decodeErrors = decodeErrors_.load();
    return s;
}

}  // namespace psshare
