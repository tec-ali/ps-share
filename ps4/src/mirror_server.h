// PS-Share – Empfangsserver fuer gespiegelte iPhone-Bilder.
//
// Protokoll (TCP, Port 9988):
//   Server -> Client:  "PSMIRROR 1\n"            (11 Bytes, direkt nach accept)
//   Client -> Server:  wiederholt Pakete:
//        4 Bytes  Magic "PSMF"
//        4 Bytes  Laenge N (uint32, big endian), N == 0 bedeutet Keepalive
//        N Bytes  JPEG-Daten
//
// Diese Datei ist plattformunabhaengig (BSD-Sockets + std::thread) und laeuft
// sowohl auf der PS4 (OpenOrbis) als auch auf Linux (fuer Tests).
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
constexpr char kHello[] = "PSMIRROR 1\n";
constexpr uint32_t kMaxFrameBytes = 8u * 1024u * 1024u;

// Ein dekodiertes Bild, RGB mit 3 Bytes pro Pixel.
struct Frame {
    int width = 0;
    int height = 0;
    uint64_t seq = 0;
    std::vector<uint8_t> rgb;
};

struct ServerStatus {
    bool clientConnected = false;
    std::string clientAddress;
    uint64_t framesReceived = 0;
    uint64_t framesDecoded = 0;
    uint64_t decodeErrors = 0;
};

class MirrorServer {
public:
    MirrorServer();
    ~MirrorServer();

    // Startet Listener- und Decoder-Thread. false bei Socket-Fehler.
    bool start(uint16_t port = kDefaultPort);
    void stop();

    // Liefert das neueste dekodierte Bild (oder nullptr).
    std::shared_ptr<const Frame> latestFrame() const;
    ServerStatus status() const;

    // Erhoeht sich bei jeder Statusaenderung (Verbinden/Trennen).
    uint64_t statusGeneration() const { return statusGen_.load(); }

private:
    void acceptLoop();
    void clientLoop(int fd, std::string addr);
    void decodeLoop();
    void submitJpeg(std::vector<uint8_t>&& jpeg);

    int listenFd_ = -1;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;
    std::thread decodeThread_;

    // Aktiver Client: nur der zuletzt "bestaetigte" Client (erstes gueltiges
    // Paket) darf Bilder liefern. Reine Such-Verbindungen verdraengen niemanden.
    mutable std::mutex clientMutex_;
    int activeFd_ = -1;
    uint64_t activeId_ = 0;
    uint64_t nextId_ = 1;
    std::string activeAddr_;
    std::atomic<uint64_t> statusGen_{0};

    // Neuestes JPEG -> Decoder ("latest wins", alte Bilder werden verworfen).
    std::mutex jpegMutex_;
    std::condition_variable jpegCv_;
    std::vector<uint8_t> pendingJpeg_;
    bool hasPending_ = false;

    mutable std::mutex frameMutex_;
    std::shared_ptr<const Frame> latest_;

    std::atomic<uint64_t> framesReceived_{0};
    std::atomic<uint64_t> framesDecoded_{0};
    std::atomic<uint64_t> decodeErrors_{0};
};

}  // namespace psshare
