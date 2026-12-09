// Linux-Testversion der PS4-App: gleicher Server und Renderer, aber statt
// auf den Bildschirm wird in PPM-Dateien geschrieben.
//
//   psshare-linux <port> <ausgabeordner> <anzahl_bilder>
//
// Schreibt <ausgabeordner>/status.ppm (Wartebildschirm) und nach jedem neuen
// Bild <ausgabeordner>/frame.ppm. Beendet sich nach <anzahl_bilder> Bildern.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "../src/mirror_server.h"
#include "../src/renderer.h"

static void writePpm(const std::string& path, const psshare::Surface& s) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", s.width, s.height);
    std::vector<uint8_t> row(size_t(s.width) * 3);
    for (int y = 0; y < s.height; y++) {
        for (int x = 0; x < s.width; x++) {
            uint32_t p = s.pixels[size_t(y) * s.pitch + x];
            row[x * 3 + 0] = (p >> 16) & 0xFF;
            row[x * 3 + 1] = (p >> 8) & 0xFF;
            row[x * 3 + 2] = p & 0xFF;
        }
        fwrite(row.data(), 1, row.size(), f);
    }
    fclose(f);
}

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "Aufruf: %s <port> <ausgabeordner> <anzahl_bilder>\n", argv[0]);
        return 2;
    }
    const uint16_t port = uint16_t(atoi(argv[1]));
    const std::string outDir = argv[2];
    const uint64_t wantFrames = strtoull(argv[3], nullptr, 10);

    std::vector<uint32_t> pixels(1920 * 1080);
    psshare::Surface surf{pixels.data(), 1920, 1080, 1920};

    psshare::StatusScreenInfo info;
    info.ipAddress = "192.168.0.42";
    info.port = port;
    info.message = "Warte auf iPhone ...";
    psshare::drawStatusScreen(surf, info);
    writePpm(outDir + "/status.ppm", surf);

    psshare::MirrorServer server;
    if (!server.start(port)) return 1;
    printf("READY\n");
    fflush(stdout);

    uint64_t shown = 0, count = 0;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (count < wantFrames && std::chrono::steady_clock::now() < deadline) {
        auto frame = server.latestFrame();
        if (frame && frame->seq != shown) {
            auto t0 = std::chrono::steady_clock::now();
            psshare::drawFrameFit(surf, *frame);
            auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
            shown = frame->seq;
            count++;
            writePpm(outDir + "/frame.ppm", surf);
            auto st = server.status();
            printf("FRAME seq=%llu size=%dx%d render_us=%lld client=%s connected=%d\n",
                   (unsigned long long)frame->seq, frame->width, frame->height, (long long)us,
                   st.clientAddress.c_str(), st.clientConnected ? 1 : 0);
            fflush(stdout);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    auto st = server.status();
    printf("DONE received=%llu decoded=%llu errors=%llu\n", (unsigned long long)st.framesReceived,
           (unsigned long long)st.framesDecoded, (unsigned long long)st.decodeErrors);
    server.stop();
    return count >= wantFrames ? 0 : 1;
}
