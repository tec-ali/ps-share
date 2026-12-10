// Linux-Testversion der PS4-App (gleicher Server-, Grafik- und UI-Code).
//
//   psshare-linux serve <port> <ausgabeordner> <anzahl_bilder> [relayhost:port code]
//       Startet den Server, schreibt nach jedem neuen Bild <ausgabe>/frame.ppm
//       und beendet sich nach <anzahl_bilder> Bildern.
//   psshare-linux shots <ausgabeordner> <schriftdatei>
//       Rendert alle Bildschirme der Oberflaeche als PPM (Design-Pruefung).

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "../src/gfx.h"
#include "../src/mirror_server.h"
#include "../src/settings.h"
#include "../src/ui.h"

using namespace psshare;

static void writePpm(const std::string& path, const Surface& s) {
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

static int serve(int argc, char** argv) {
    const uint16_t port = uint16_t(atoi(argv[2]));
    const std::string outDir = argv[3];
    const uint64_t wantFrames = strtoull(argv[4], nullptr, 10);

    std::vector<uint32_t> pixels(1920 * 1080);
    Surface surf{pixels.data(), 1920, 1080, 1920};

    MirrorServer server;
    server.setStreamLimit(1280, 720);
    if (!server.start(port)) return 1;
    if (argc >= 7) {
        std::string hp = argv[5];
        size_t colon = hp.rfind(':');
        server.setRelay(hp.substr(0, colon), uint16_t(atoi(hp.c_str() + colon + 1)), argv[6]);
    }
    printf("READY\n");
    fflush(stdout);

    uint64_t shown = 0, count = 0;
    RelayState lastRelay = RelayState::Off;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(40);
    while (count < wantFrames && std::chrono::steady_clock::now() < deadline) {
        auto st = server.status();
        if (st.relayState != lastRelay) {
            lastRelay = st.relayState;
            printf("RELAY state=%d msg=%s\n", int(st.relayState), st.relayMessage.c_str());
            fflush(stdout);
        }
        auto frame = server.latestFrame();
        if (frame && frame->seq != shown) {
            auto t0 = std::chrono::steady_clock::now();
            drawFrame(surf, *frame, DisplayMode::Fit);
            auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
            shown = frame->seq;
            count++;
            writePpm(outDir + "/frame.ppm", surf);
            printf("FRAME seq=%llu size=%dx%d render_us=%lld client=%s connected=%d remote=%d\n",
                   (unsigned long long)frame->seq, frame->width, frame->height, (long long)us,
                   st.clientAddress.c_str(), st.clientConnected ? 1 : 0, st.clientIsRemote ? 1 : 0);
            fflush(stdout);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    auto st = server.status();
    printf("DONE received=%llu decoded=%llu errors=%llu\n", (unsigned long long)st.framesReceived,
           (unsigned long long)st.framesDecoded, (unsigned long long)st.decodeErrors);
    fflush(stdout);
    server.stop();
    return count >= wantFrames ? 0 : 1;
}

// Testbild fuer die Spiegelansicht: Farbverlauf mit "Handy-Oberflaeche"
static std::shared_ptr<Frame> makeFakeFrame(int w, int h) {
    auto f = std::make_shared<Frame>();
    f->width = w;
    f->height = h;
    f->seq = 1;
    f->rgb.resize(size_t(w) * h * 3);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t* p = &f->rgb[(size_t(y) * w + x) * 3];
            p[0] = uint8_t(40 + 180 * x / w);
            p[1] = uint8_t(60 + 120 * y / h);
            p[2] = uint8_t(200 - 100 * x / w);
        }
    return f;
}

static int shots(char** argv) {
    const std::string out = argv[2];
    Font font;
    if (!font.load(argv[3])) {
        fprintf(stderr, "Schrift nicht ladbar\n");
        return 1;
    }
    std::vector<uint32_t> pixels(1920 * 1080);
    Surface s{pixels.data(), 1920, 1080, 1920};

    Settings settings;
    settings.code = "482913";
    MirrorServer server;  // nicht gestartet – nur Status
    Ui ui(settings, server, font);
    ui.setIpAddress("192.168.178.42");

    double t = 2.0;
    auto shot = [&](const std::string& name) {
        ui.render(s, t);
        writePpm(out + "/" + name + ".ppm", s);
        printf("SHOT %s\n", name.c_str());
    };

    shot("01_home");
    settings.relayEnabled = true;
    settings.relayHost = "relay.example.com";
    t += 1;
    shot("02_home_remote");

    ui.input(Button::Options);
    t += 1;
    for (int i = 0; i < 20; i++) { t += 1.0 / 60; ui.render(s, t); }
    shot("03_menu");

    ui.input(Button::Right);  // Thema wechseln
    for (int k = 0; k < 4; k++) {
        ui.input(Button::Down);
        for (int i = 0; i < 20; i++) { t += 1.0 / 60; ui.render(s, t); }
    }
    shot("04_menu_theme2");

    ui.input(Button::Circle);
    int n = 0;
    themes(&n);
    for (int th = 0; th < n; th++) {
        settings.theme = th;
        t += 0.5;
        shot("05_theme_" + std::to_string(th));
    }
    settings.theme = 0;

    ui.input(Button::Options);
    for (int k = 0; k < 6; k++) ui.input(Button::Down);  // Relay-Server
    ui.input(Button::Cross);
    ui.input(Button::Cross);
    ui.input(Button::Right);
    ui.input(Button::Cross);
    for (int i = 0; i < 10; i++) { t += 1.0 / 60; ui.render(s, t); }
    t = std::floor(t) + 0.2;
    shot("06_keyboard");
    ui.input(Button::Circle);
    ui.input(Button::Circle);

    // Spiegelansicht mit Statistik und Menue (Bild direkt zeichnen)
    auto frame = makeFakeFrame(390, 844);
    drawFrame(s, *frame, DisplayMode::Fit);
    writePpm(out + "/07_mirror_fit.ppm", s);
    drawFrame(s, *frame, DisplayMode::Fill);
    writePpm(out + "/08_mirror_fill.ppm", s);
    printf("SHOT mirror\n");

    // Einstellungen speichern/laden
    std::string ini = out + "/sub/dir/settings.ini";
    settings.theme = 3;
    settings.streamRes = 2;
    settings.save(ini);
    Settings loaded;
    loaded.load(ini);
    if (loaded.theme != 3 || loaded.streamRes != 2 || loaded.relayHost != "relay.example.com" ||
        loaded.code != "482913") {
        fprintf(stderr, "Einstellungen nicht korrekt gespeichert\n");
        return 1;
    }
    printf("SETTINGS OK\n");
    return 0;
}

// Misst, wie lange ein Bild im Startbildschirm und im Menue dauert.
static int bench(char** argv) {
    Font font;
    if (!font.load(argv[2])) return 1;
    std::vector<uint32_t> pixels(1920 * 1080);
    Surface s{pixels.data(), 1920, 1080, 1920};
    Settings settings;
    settings.code = "482913";
    MirrorServer server;
    Ui ui(settings, server, font);
    ui.setIpAddress("192.168.178.42");
    double t = 1.0;
    auto run = [&](const char* name, int frames, bool scroll) {
        for (int i = 0; i < 20; i++) { t += 1.0 / 60; ui.render(s, t); }  // aufwaermen
        double total = 0, worst = 0;
        for (int i = 0; i < frames; i++) {
            t += 1.0 / 60;
            if (scroll && i % 8 == 0) ui.input(Button::Down);
            auto a = std::chrono::steady_clock::now();
            ui.render(s, t);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
            total += ms;
            worst = std::max(worst, ms);
        }
        printf("BENCH %-6s %6.2f ms/Bild im Schnitt, %6.2f ms max\n", name, total / frames, worst);
    };
    run("home", 240, false);
    ui.input(Button::Options);
    run("menu", 240, true);
    return 0;
}

int main(int argc, char** argv) {
    if (argc >= 5 && strcmp(argv[1], "serve") == 0) return serve(argc, argv);
    if (argc >= 4 && strcmp(argv[1], "shots") == 0) return shots(argv);
    if (argc >= 3 && strcmp(argv[1], "bench") == 0) return bench(argv);
    fprintf(stderr, "Aufruf: %s serve <port> <ordner> <bilder> [relay:port code] | shots <ordner> <ttf>\n", argv[0]);
    return 2;
}
