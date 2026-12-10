// PS-Share – PS4-Homebrew-App (OpenOrbis Toolchain).
// Zeigt das gespiegelte Handy-Bild im Vollbild; Menue ueber die OPTIONS-Taste.

#include <stddef.h>
#include <orbis/NetCtl.h>
#include <orbis/Net.h>
#include <orbis/Pad.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>

#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "gfx.h"
#include "mirror_server.h"
#include "settings.h"
#include "ui.h"

namespace {

constexpr int kWidth = 1920;
constexpr int kHeight = 1080;
constexpr int kNumBuffers = 2;
const char* kSettingsPath = "/data/psshare/settings.ini";
const char* kFontPath = "/app0/assets/fonts/Gontserrat-Regular.ttf";

struct VideoOut {
    int handle = -1;
    OrbisKernelEqueue flipQueue = 0;
    void* buffers[kNumBuffers] = {};
    int current = 0;
    int64_t flipArg = 0;

    bool init() {
        handle = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
        if (handle < 0) return false;
        if (sceKernelCreateEqueue(&flipQueue, "psshare flip") < 0) return false;
        sceVideoOutAddFlipEvent(flipQueue, handle, nullptr);

        const size_t fbSize = size_t(kWidth) * kHeight * 4;
        const size_t align = 0x200000;
        const size_t fbAligned = (fbSize + align - 1) / align * align;
        const size_t total = fbAligned * kNumBuffers;

        off_t physAddr = 0;
        if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), total, align, 3, &physAddr) < 0)
            return false;
        void* mem = nullptr;
        if (sceKernelMapDirectMemory(&mem, total, 0x33, 0, physAddr, align) < 0) {
            sceKernelReleaseDirectMemory(physAddr, total);
            return false;
        }
        for (int i = 0; i < kNumBuffers; i++) {
            buffers[i] = static_cast<char*>(mem) + fbAligned * i;
            memset(buffers[i], 0, fbSize);
        }
        OrbisVideoOutBufferAttribute attr;
        sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, kWidth, kHeight, kWidth);
        if (sceVideoOutRegisterBuffers(handle, 0, buffers, kNumBuffers, &attr) != 0) return false;
        sceVideoOutSetFlipRate(handle, 0);
        return true;
    }

    // Der Bildspeicher der Grafikkarte ist fuer die CPU nur schnell beschreibbar,
    // Lesen ist extrem langsam. Deshalb wird in normalem RAM gezeichnet und das
    // fertige Bild nur noch am Stueck hineinkopiert.
    void present(const uint32_t* canvas) {
        uint32_t* dst = static_cast<uint32_t*>(buffers[current]);
        const size_t half = size_t(kWidth) * kHeight / 2;
        std::thread t([=] { memcpy(dst, canvas, half * 4); });
        memcpy(dst + half, canvas + half, half * 4);
        t.join();
        flip();
    }

    void flip() {
        flipArg++;
        sceVideoOutSubmitFlip(handle, current, ORBIS_VIDEO_OUT_FLIP_VSYNC, flipArg);
        for (;;) {
            OrbisVideoOutFlipStatus st;
            sceVideoOutGetFlipStatus(handle, &st);
            if (st.flipArg >= flipArg) break;
            OrbisKernelEvent evt;
            int count = 0;
            if (sceKernelWaitEqueue(flipQueue, &evt, 1, &count, nullptr) != 0) break;
        }
        current = (current + 1) % kNumBuffers;
    }
};

// Controller mit Tastenwiederholung fuer das Steuerkreuz.
struct Pad {
    int handle = -1;
    uint32_t prev = 0;
    uint32_t heldButton = 0;
    double heldSince = 0, lastRepeat = 0;

    bool init() {
        if (scePadInit() != 0) return false;
        OrbisUserServiceInitializeParams param;
        param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
        sceUserServiceInitialize(&param);
        int userId = -1;
        sceUserServiceGetInitialUser(&userId);
        handle = scePadOpen(userId, 0, 0, nullptr);
        return handle >= 0;
    }

    template <typename F>
    void poll(double now, F&& emit) {
        if (handle < 0) return;
        // Gepuffert lesen: so geht kein kurzer Tastendruck verloren, auch wenn ein
        // Bild einmal laenger dauert.
        OrbisPadData samples[16];
        int count = scePadRead(handle, samples, 16);
        if (count <= 0) {
            if (scePadReadState(handle, &samples[0]) != 0) return;
            count = 1;
        }
        struct Map { uint32_t mask; psshare::Button btn; } map[] = {
            {ORBIS_PAD_BUTTON_UP, psshare::Button::Up},       {ORBIS_PAD_BUTTON_DOWN, psshare::Button::Down},
            {ORBIS_PAD_BUTTON_LEFT, psshare::Button::Left},   {ORBIS_PAD_BUTTON_RIGHT, psshare::Button::Right},
            {ORBIS_PAD_BUTTON_CROSS, psshare::Button::Cross}, {ORBIS_PAD_BUTTON_CIRCLE, psshare::Button::Circle},
            {ORBIS_PAD_BUTTON_SQUARE, psshare::Button::Square},
            {ORBIS_PAD_BUTTON_TRIANGLE, psshare::Button::Triangle},
            {ORBIS_PAD_BUTTON_OPTIONS, psshare::Button::Options}, {ORBIS_PAD_BUTTON_L1, psshare::Button::L1},
            {ORBIS_PAD_BUTTON_R1, psshare::Button::R1},
        };
        uint32_t b = prev;
        for (int i = 0; i < count; i++) {
            if (!samples[i].connected) continue;
            b = samples[i].buttons;
            const uint32_t pressed = b & ~prev;
            for (const auto& m : map) {
                if (pressed & m.mask) {
                    emit(m.btn);
                    heldButton = m.mask;
                    heldSince = now;
                    lastRepeat = now;
                }
            }
            if (!(b & heldButton)) heldButton = 0;
            prev = b;
        }
        // Gehaltenes Steuerkreuz wiederholen
        const uint32_t dpad = ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN | ORBIS_PAD_BUTTON_LEFT | ORBIS_PAD_BUTTON_RIGHT;
        if ((heldButton & dpad) && (b & heldButton) && now - heldSince > 0.35 && now - lastRepeat > 0.09) {
            for (const auto& m : map)
                if (m.mask == heldButton) emit(m.btn);
            lastRepeat = now;
        }
    }
};

std::string queryIpAddress() {
    OrbisNetCtlInfo info;
    memset(&info, 0, sizeof(info));
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &info) == 0 && info.ip_address[0] != '\0') {
        info.ip_address[sizeof(info.ip_address) - 1] = '\0';
        std::string ip(info.ip_address);
        if (ip != "0.0.0.0") return ip;
    }
    return std::string();
}

bool ps4Resolve(const std::string& host, uint32_t* ip) {
    static int pool = -1;
    if (pool < 0) pool = sceNetPoolCreate("psshare_dns", 16 * 1024, 0);
    if (pool < 0) return false;
    int rid = sceNetResolverCreate("psshare_res", pool, 0);
    if (rid < 0) return false;
    OrbisNetInAddr addr;
    addr.s_addr = 0;
    int rc = sceNetResolverStartNtoa(rid, host.c_str(), &addr, 0, 0, 0);
    sceNetResolverDestroy(rid);
    if (rc < 0 || addr.s_addr == 0) return false;
    *ip = addr.s_addr;
    return true;
}

double secondsNow() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return duration<double>(steady_clock::now() - start).count();
}

}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("[psshare] Start\n");

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NETCTL);
    sceNetInit();
    sceNetCtlInit();

    VideoOut video;
    if (!video.init()) {
        printf("[psshare] Videoausgabe konnte nicht gestartet werden\n");
        for (;;) sceKernelUsleep(1000000);
    }
    Pad pad;
    if (!pad.init()) printf("[psshare] Controller nicht verfuegbar\n");

    psshare::Font font;
    if (!font.load(kFontPath)) printf("[psshare] Schrift nicht gefunden: %s\n", kFontPath);

    psshare::Settings settings;
    settings.load(kSettingsPath);
    settings.ensureCode();
    settings.save(kSettingsPath);

    psshare::MirrorServer server;
    server.setResolver(ps4Resolve);
    server.start(psshare::kDefaultPort);

    psshare::Ui ui(settings, server, font);
    ui.setPort(psshare::kDefaultPort);

    auto apply = [&]() {
        int n = 0;
        const auto* res = psshare::streamResolutions(&n);
        server.setStreamLimit(res[settings.streamRes].width, res[settings.streamRes].height);
        if (settings.relayEnabled && !settings.relayHost.empty())
            server.setRelay(settings.relayHost, uint16_t(settings.relayPort), settings.code);
        else
            server.setRelay("", 0, "");
    };
    ui.onSettingsChanged = [&]() {
        apply();
        settings.save(kSettingsPath);
    };
    apply();

    std::vector<uint32_t> canvasPixels(size_t(kWidth) * kHeight, 0xFF000000u);
    const psshare::Surface canvas{canvasPixels.data(), kWidth, kHeight, kWidth};

    double lastIpCheck = -10;
    for (;;) {
        const double now = secondsNow();
        if (now - lastIpCheck > 3) {
            lastIpCheck = now;
            ui.setIpAddress(queryIpAddress());
        }
        pad.poll(now, [&](psshare::Button b) { ui.input(b); });

        if (ui.render(canvas, now)) {
            video.present(canvasPixels.data());
        } else {
            sceKernelUsleep(4000);
        }
    }
    return 0;
}
