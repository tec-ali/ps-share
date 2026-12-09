// PS-Share – PS4-Homebrew-App (OpenOrbis Toolchain).
// Zeigt gespiegelte iPhone-Bilder im Vollbild an.

#include <orbis/NetCtl.h>
#include <orbis/Sysmodule.h>
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>

#include <chrono>
#include <string>

#include "mirror_server.h"
#include "renderer.h"

namespace {

constexpr int kWidth = 1920;
constexpr int kHeight = 1080;
constexpr int kNumBuffers = 2;

struct VideoOut {
    int handle = -1;
    OrbisKernelEqueue flipQueue = 0;
    void* buffers[kNumBuffers] = {};
    int current = 0;
    int64_t flipArg = 0;

    bool init() {
        handle = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
        if (handle < 0) {
            printf("[psshare] sceVideoOutOpen fehlgeschlagen: 0x%x\n", handle);
            return false;
        }
        if (sceKernelCreateEqueue(&flipQueue, "psshare flip") < 0) return false;
        sceVideoOutAddFlipEvent(flipQueue, handle, nullptr);

        const size_t fbSize = size_t(kWidth) * kHeight * 4;
        const size_t align = 0x200000;
        const size_t fbAligned = (fbSize + align - 1) / align * align;
        const size_t total = fbAligned * kNumBuffers;

        off_t physAddr = 0;
        if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), total, align, 3, &physAddr) < 0) {
            printf("[psshare] Direct-Memory konnte nicht reserviert werden\n");
            return false;
        }
        void* mem = nullptr;
        if (sceKernelMapDirectMemory(&mem, total, 0x33, 0, physAddr, align) < 0) {
            printf("[psshare] Direct-Memory konnte nicht gemappt werden\n");
            sceKernelReleaseDirectMemory(physAddr, total);
            return false;
        }
        for (int i = 0; i < kNumBuffers; i++) {
            buffers[i] = static_cast<char*>(mem) + fbAligned * i;
            memset(buffers[i], 0, fbSize);
        }

        OrbisVideoOutBufferAttribute attr;
        // 0x80000000 = A8R8G8B8 sRGB, Tiling 1 = linear
        sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, kWidth, kHeight, kWidth);
        if (sceVideoOutRegisterBuffers(handle, 0, buffers, kNumBuffers, &attr) != 0) {
            printf("[psshare] Framebuffer-Registrierung fehlgeschlagen\n");
            return false;
        }
        sceVideoOutSetFlipRate(handle, 0);  // 60 Hz
        return true;
    }

    psshare::Surface backSurface() const {
        psshare::Surface s;
        s.pixels = static_cast<uint32_t*>(buffers[current]);
        s.width = kWidth;
        s.height = kHeight;
        s.pitch = kWidth;
        return s;
    }

    void flip() {
        flipArg++;
        sceVideoOutSubmitFlip(handle, current, ORBIS_VIDEO_OUT_FLIP_VSYNC, flipArg);
        // Warten, bis genau dieser Flip angezeigt wird.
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

}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("[psshare] Start\n");

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NETCTL);
    sceNetCtlInit();

    VideoOut video;
    if (!video.init()) {
        for (;;) sceKernelUsleep(1000000);
    }

    psshare::MirrorServer server;
    psshare::StatusScreenInfo info;
    info.port = psshare::kDefaultPort;
    info.message = "Warte auf iPhone ...";

    if (!server.start(psshare::kDefaultPort)) {
        info.message = "FEHLER: Port 9988 belegt - App neu starten";
    }

    uint64_t shownSeq = 0;
    uint64_t shownStatusGen = ~0ull;
    std::string shownIp = "-";
    bool wasConnected = false;
    int buffersToRefresh = 0;  // Statusbild in beide Puffer zeichnen
    auto lastIpCheck = std::chrono::steady_clock::now() - std::chrono::seconds(10);

    for (;;) {
        auto now = std::chrono::steady_clock::now();
        if (now - lastIpCheck > std::chrono::seconds(3)) {
            lastIpCheck = now;
            info.ipAddress = queryIpAddress();
        }

        const uint64_t gen = server.statusGeneration();
        const bool connected = server.status().clientConnected;
        auto frame = server.latestFrame();

        bool redraw = false;
        if (connected) {
            // Neues Bild anzeigen (beim Verbinden auch das zuletzt empfangene).
            if (frame && (frame->seq != shownSeq || !wasConnected)) {
                psshare::drawFrameFit(video.backSurface(), *frame);
                shownSeq = frame->seq;
                redraw = true;
            }
        } else {
            if (gen != shownStatusGen || info.ipAddress != shownIp || wasConnected) {
                buffersToRefresh = kNumBuffers;
            }
            if (buffersToRefresh > 0) {
                psshare::drawStatusScreen(video.backSurface(), info);
                buffersToRefresh--;
                redraw = true;
            }
            shownIp = info.ipAddress;
        }
        wasConnected = connected;
        shownStatusGen = gen;

        if (redraw) {
            video.flip();
        } else {
            sceKernelUsleep(4000);
        }
    }
    return 0;
}
