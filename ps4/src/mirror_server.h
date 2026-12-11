// PS-Share – Empfangsserver fuer gespiegelte Handy-Bilder.
//
// Protokoll v2 (TCP, direkt Port 9988 oder ueber Relay):
//   Server -> Handy:  "PSMIRROR 2\n"            (11 Bytes, direkt nach dem Verbinden)
//   Server -> Handy:  "RES <breite> <hoehe>\n"   Wunsch-Aufloesung, 0 0 = Handy entscheidet
//                                                (direkt nach dem Hello und bei jeder Aenderung)
//   Handy -> Server:  wiederholt Pakete:
//        4 Bytes  Magic "PSMF"
//        4 Bytes  Laenge N (uint32, big endian), N == 0 bedeutet Keepalive
//        N Bytes  JPEG-Daten
//
// Fernverbindung: die PS4 verbindet sich ausgehend mit einem Relay-Server
// (siehe relay/relay.py), meldet sich mit "PSRELAY HOST <code>\n" an und
// wartet auf "GO\n". Danach laeuft dieselbe Sitzung wie bei einer direkten
// Verbindung.
//
// Plattformunabhaengig (BSD-Sockets + std::thread): laeuft auf der PS4
// (OpenOrbis) und auf Linux (fuer Tests).
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace psshare {

constexpr uint16_t kDefaultPort = 9988;
constexpr char kHello[] = "PSMIRROR 2\n";
constexpr uint32_t kMaxFrameBytes = 8u * 1024u * 1024u;

struct Frame {
    int width = 0;
    int height = 0;
    uint64_t seq = 0;
    std::vector<uint8_t> rgb;  // 3 Bytes pro Pixel
};

enum class RelayState { Off, Connecting, Waiting, Error };

struct ServerStatus {
    bool clientConnected = false;
    bool clientIsRemote = false;
    std::string clientAddress;
    uint64_t framesReceived = 0;
    uint64_t framesDecoded = 0;
    uint64_t decodeErrors = 0;
    uint64_t bytesReceived = 0;
    RelayState relayState = RelayState::Off;
    std::string relayMessage;
};

// Wandelt einen Hostnamen in eine IPv4-Adresse (Netzwerk-Byte-Reihenfolge) um.
// Die PS4 setzt hier ihren eigenen DNS-Resolver ein.
using ResolveFn = bool (*)(const std::string& host, uint32_t* ipv4NetworkOrder);

class MirrorServer {
public:
    MirrorServer();
    ~MirrorServer();

    bool start(uint16_t port = kDefaultPort);
    void stop();

    // Relay: leerer Host = aus.
    void setRelay(const std::string& host, uint16_t port, const std::string& code);
    void setResolver(ResolveFn fn) { resolver_ = fn; }

    // Gewuenschte Stream-Aufloesung (0,0 = automatisch). Wird sofort an das Handy geschickt.
    void setStreamLimit(int width, int height);

    std::shared_ptr<const Frame> latestFrame() const;
    ServerStatus status() const;
    uint64_t statusGeneration() const { return statusGen_.load(); }

private:
    void acceptLoop();
    void relayLoop();
    void clientLoop(int fd, std::string addr, bool remote);
    void decodeLoop();
    void submitJpeg(std::vector<uint8_t>&& jpeg);
    bool sendControl(int fd);
    void setRelayStatus(RelayState state, const std::string& msg);
    int connectRelay(const std::string& host, uint16_t port, std::string* error);

    int listenFd_ = -1;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;
    std::thread decodeThread_;
    std::thread relayThread_;
    ResolveFn resolver_ = nullptr;

    mutable std::mutex clientMutex_;
    int activeFd_ = -1;
    uint64_t activeId_ = 0;
    uint64_t nextId_ = 1;
    std::string activeAddr_;
    bool activeRemote_ = false;
    std::atomic<uint64_t> statusGen_{0};
    int limitW_ = 0, limitH_ = 0;
    std::mutex sendMutex_;

    // Relay-Konfiguration
    mutable std::mutex relayMutex_;
    std::condition_variable relayCv_;
    std::string relayHost_;
    uint16_t relayPort_ = 9989;
    std::string relayCode_;
    uint64_t relayConfigGen_ = 0;
    int relayFd_ = -1;
    RelayState relayState_ = RelayState::Off;
    std::string relayMessage_;

    std::mutex jpegMutex_;
    std::condition_variable jpegCv_;
    std::vector<uint8_t> pendingJpeg_;
    bool hasPending_ = false;

    mutable std::mutex frameMutex_;
    std::shared_ptr<const Frame> latest_;

    std::atomic<uint64_t> framesReceived_{0};
    std::atomic<uint64_t> framesDecoded_{0};
    std::atomic<uint64_t> decodeErrors_{0};
    std::atomic<uint64_t> bytesReceived_{0};
};

}  // namespace psshare
