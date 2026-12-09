#include "renderer.h"

#include <algorithm>
#include <cstring>
#include <thread>

#include "../third_party/font8x8_basic.h"

namespace psshare {

namespace {

inline uint32_t packRgb(uint32_t r, uint32_t g, uint32_t b) {
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

}  // namespace

void fillRect(const Surface& dst, int x, int y, int w, int h, uint32_t color) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(dst.width, x + w), y1 = std::min(dst.height, y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t* row = dst.pixels + size_t(yy) * dst.pitch;
        std::fill(row + x0, row + x1, color);
    }
}

void drawFrameFit(const Surface& dst, const Frame& frame) {
    const int sw = frame.width, sh = frame.height;
    if (sw <= 0 || sh <= 0) {
        fillRect(dst, 0, 0, dst.width, dst.height, 0xFF000000u);
        return;
    }

    // Zielrechteck mit gleichem Seitenverhaeltnis, zentriert.
    int dw = dst.width;
    int dh = int(int64_t(sh) * dw / sw);
    if (dh > dst.height) {
        dh = dst.height;
        dw = int(int64_t(sw) * dh / sh);
    }
    dw = std::max(1, dw);
    dh = std::max(1, dh);
    const int ox = (dst.width - dw) / 2;
    const int oy = (dst.height - dh) / 2;

    // Schwarze Balken.
    fillRect(dst, 0, 0, dst.width, oy, 0xFF000000u);
    fillRect(dst, 0, oy + dh, dst.width, dst.height - (oy + dh), 0xFF000000u);
    fillRect(dst, 0, oy, ox, dh, 0xFF000000u);
    fillRect(dst, ox + dw, oy, dst.width - (ox + dw), dh, 0xFF000000u);

    // Spaltentabelle (wird nur bei geaenderter Groesse neu berechnet).
    static std::vector<int> xs0, xs1;
    static std::vector<uint16_t> xf;
    static int cachedSw = -1, cachedDw = -1;
    if (cachedSw != sw || cachedDw != dw) {
        xs0.resize(dw);
        xs1.resize(dw);
        xf.resize(dw);
        for (int x = 0; x < dw; x++) {
            // Pixelmitten aufeinander abbilden, 8 Bit Nachkommastellen.
            int64_t fx = ((int64_t(x) * 2 + 1) * sw * 256) / (int64_t(dw) * 2) - 128;
            if (fx < 0) fx = 0;
            int ix = int(fx >> 8);
            if (ix >= sw - 1) {
                xs0[x] = xs1[x] = (sw - 1) * 3;
                xf[x] = 0;
            } else {
                xs0[x] = ix * 3;
                xs1[x] = (ix + 1) * 3;
                xf[x] = uint16_t(fx & 0xFF);
            }
        }
        cachedSw = sw;
        cachedDw = dw;
    }

    const uint8_t* src = frame.rgb.data();
    const size_t srcStride = size_t(sw) * 3;
    const int* tx0 = xs0.data();
    const int* tx1 = xs1.data();
    const uint16_t* tf = xf.data();

    auto rows = [=](int yBegin, int yEnd) {
    for (int y = yBegin; y < yEnd; y++) {
        int64_t fy = ((int64_t(y) * 2 + 1) * sh * 256) / (int64_t(dh) * 2) - 128;
        if (fy < 0) fy = 0;
        int iy = int(fy >> 8);
        uint32_t wy = uint32_t(fy & 0xFF);
        if (iy >= sh - 1) {
            iy = sh - 1;
            wy = 0;
        }
        const uint8_t* r0 = src + size_t(iy) * srcStride;
        const uint8_t* r1 = (iy + 1 < sh) ? r0 + srcStride : r0;
        const uint32_t wy1 = wy, wy0 = 256 - wy;

        uint32_t* out = dst.pixels + size_t(oy + y) * dst.pitch + ox;
        for (int x = 0; x < dw; x++) {
            const uint32_t wx1 = tf[x], wx0 = 256 - wx1;
            const uint8_t* a = r0 + tx0[x];
            const uint8_t* b = r0 + tx1[x];
            const uint8_t* c = r1 + tx0[x];
            const uint8_t* d = r1 + tx1[x];
            uint32_t rr = ((a[0] * wx0 + b[0] * wx1) * wy0 + (c[0] * wx0 + d[0] * wx1) * wy1) >> 16;
            uint32_t gg = ((a[1] * wx0 + b[1] * wx1) * wy0 + (c[1] * wx0 + d[1] * wx1) * wy1) >> 16;
            uint32_t bb = ((a[2] * wx0 + b[2] * wx1) * wy0 + (c[2] * wx0 + d[2] * wx1) * wy1) >> 16;
            out[x] = packRgb(rr, gg, bb);
        }
    }
    };

    // Auf mehrere Kerne verteilen (PS4: 8 langsame Jaguar-Kerne).
    constexpr int kThreads = 4;
    std::thread workers[kThreads - 1];
    for (int t = 1; t < kThreads; t++) {
        workers[t - 1] = std::thread(rows, dh * t / kThreads, dh * (t + 1) / kThreads);
    }
    rows(0, dh / kThreads);
    for (auto& w : workers) w.join();
}

int textWidth(const std::string& text, int scale) { return int(text.size()) * 8 * scale; }

void drawText(const Surface& dst, int x, int y, const std::string& text, int scale, uint32_t color) {
    int cx = x;
    for (unsigned char ch : text) {
        if (ch >= 128) ch = '?';
        const unsigned char* glyph = font8x8_basic[ch];
        for (int row = 0; row < 8; row++) {
            const unsigned bits = glyph[row];
            if (!bits) continue;
            for (int col = 0; col < 8; col++) {
                if (bits & (1u << col)) {
                    fillRect(dst, cx + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
        cx += 8 * scale;
    }
}

void drawStatusScreen(const Surface& dst, const StatusScreenInfo& info) {
    const uint32_t bg = 0xFF101826u;
    const uint32_t accent = 0xFF2F7DF6u;
    const uint32_t white = 0xFFFFFFFFu;
    const uint32_t grey = 0xFFAAB4C3u;

    fillRect(dst, 0, 0, dst.width, dst.height, bg);
    fillRect(dst, 0, 0, dst.width, 12, accent);

    auto centered = [&](int y, const std::string& s, int scale, uint32_t color) {
        // Zu breite Zeilen automatisch verkleinern.
        while (scale > 1 && textWidth(s, scale) > dst.width - 40) scale--;
        drawText(dst, (dst.width - textWidth(s, scale)) / 2, y, s, scale, color);
    };

    const int s = std::max(1, dst.height / 270);  // 4 bei 1080p
    centered(dst.height * 12 / 100, "PS-Share", s * 3, white);
    centered(dst.height * 30 / 100, info.message, s * 2, accent);

    centered(dst.height * 40 / 100, "Adresse dieser PS4:", s, grey);
    std::string addr = info.ipAddress.empty() ? std::string("wird ermittelt ...")
                                              : info.ipAddress + ":" + std::to_string(info.port);
    centered(dst.height * 40 / 100 + s * 8 * 2, addr, s * 2, white);

    const char* steps[] = {
        "1. iPhone und PS4 im selben WLAN / Netzwerk",
        "2. App \"PS-Share\" auf dem iPhone oeffnen",
        "3. \"PS4 suchen\" tippen (oder obige IP eintragen)",
        "4. \"Spiegeln starten\" tippen - fertig",
    };
    int y = dst.height * 56 / 100;
    for (const char* line : steps) {
        centered(y, line, s, grey);
        y += s * 8 * 2;
    }

    centered(dst.height - s * 8 * 3, "PS-Taste: App verlassen", s, grey);
}

}  // namespace psshare
