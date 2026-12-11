#include "gfx.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <thread>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../third_party/stb_truetype.h"
#pragma GCC diagnostic pop

namespace psshare {

// ---------------------------------------------------------------------------
// Grundfunktionen

static inline uint32_t blendPixel(uint32_t dst, uint32_t src, int a) {
    if (a >= 255) return src | 0xFF000000u;
    if (a <= 0) return dst;
    const uint32_t ia = 256 - uint32_t(a), sa = uint32_t(a) + 1;
    uint32_t r = (((src >> 16) & 0xFF) * sa + ((dst >> 16) & 0xFF) * ia) >> 8;
    uint32_t g = (((src >> 8) & 0xFF) * sa + ((dst >> 8) & 0xFF) * ia) >> 8;
    uint32_t b = ((src & 0xFF) * sa + (dst & 0xFF) * ia) >> 8;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

uint32_t mix(uint32_t a, uint32_t b, int t) {
    t = std::max(0, std::min(256, t));
    auto ch = [&](int sh) { return ((((a >> sh) & 0xFF) * uint32_t(256 - t) + ((b >> sh) & 0xFF) * uint32_t(t)) >> 8) << sh; };
    return 0xFF000000u | ch(16) | ch(8) | ch(0);
}

void fillRect(const Surface& s, int x, int y, int w, int h, uint32_t color) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(s.width, x + w), y1 = std::min(s.height, y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t* row = s.pixels + size_t(yy) * s.pitch;
        std::fill(row + x0, row + x1, color);
    }
}

void blendRect(const Surface& s, int x, int y, int w, int h, uint32_t color, int alpha) {
    if (alpha >= 255) {
        fillRect(s, x, y, w, h, color);
        return;
    }
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(s.width, x + w), y1 = std::min(s.height, y + h);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t* row = s.pixels + size_t(yy) * s.pitch;
        for (int xx = x0; xx < x1; xx++) row[xx] = blendPixel(row[xx], color, alpha);
    }
}

static inline void blendAt(const Surface& s, int x, int y, uint32_t color, int a) {
    if (x < 0 || y < 0 || x >= s.width || y >= s.height || a <= 0) return;
    uint32_t& p = s.pixels[size_t(y) * s.pitch + x];
    p = blendPixel(p, color, a);
}

// Horizontale Spanne mit weichen (Teil-)Pixeln an den Enden.
static void span(const Surface& s, int y, float xl, float xr, uint32_t color, int alpha) {
    if (y < 0 || y >= s.height || xr <= xl) return;
    int il = int(std::ceil(xl)), ir = int(std::floor(xr));
    if (il > ir) {
        blendAt(s, int(std::floor(xl)), y, color, int(alpha * (xr - xl)));
        return;
    }
    blendAt(s, il - 1, y, color, int(alpha * (il - xl)));
    blendAt(s, ir, y, color, int(alpha * (xr - ir)));
    blendRect(s, il, y, ir - il, 1, color, alpha);
}

void roundRect(const Surface& s, int x, int y, int w, int h, int radius, uint32_t color, int alpha) {
    radius = std::max(0, std::min(radius, std::min(w, h) / 2));
    for (int row = 0; row < h; row++) {
        float inset = 0;
        float cy = row + 0.5f;
        float d = -1;
        if (cy < radius) d = radius - cy;
        else if (cy > h - radius) d = cy - (h - radius);
        if (d >= 0) inset = radius - std::sqrt(std::max(0.0f, float(radius) * radius - d * d));
        span(s, y + row, x + inset, x + w - inset, color, alpha);
    }
}

void roundRectOutline(const Surface& s, int x, int y, int w, int h, int radius, int t, uint32_t color, int alpha) {
    // Aussenkontur minus Innenkontur, pro Zeile berechnet.
    radius = std::max(0, std::min(radius, std::min(w, h) / 2));
    const int ri = std::max(0, radius - t);
    for (int row = 0; row < h; row++) {
        float cy = row + 0.5f;
        auto insetFor = [&](float top, float height, float r) {
            float d = -1;
            float ly = cy - top;
            if (ly < r) d = r - ly;
            else if (ly > height - r) d = ly - (height - r);
            return d >= 0 ? r - std::sqrt(std::max(0.0f, r * r - d * d)) : 0.0f;
        };
        float outer = insetFor(0, float(h), float(radius));
        if (row < t || row >= h - t) {
            span(s, y + row, x + outer, x + w - outer, color, alpha);
            continue;
        }
        float inner = t + insetFor(float(t), float(h - 2 * t), float(ri));
        span(s, y + row, x + outer, x + inner, color, alpha);
        span(s, y + row, x + w - inner, x + w - outer, color, alpha);
    }
}

void circle(const Surface& s, float cx, float cy, float r, uint32_t color, int alpha) {
    int y0 = int(std::floor(cy - r)), y1 = int(std::ceil(cy + r));
    for (int y = y0; y <= y1; y++) {
        float dy = (y + 0.5f) - cy;
        if (std::fabs(dy) >= r) continue;
        float hw = std::sqrt(r * r - dy * dy);
        span(s, y, cx - hw, cx + hw, color, alpha);
    }
}

void ring(const Surface& s, float cx, float cy, float r, float t, uint32_t color, int alpha) {
    const float ro = r + t * 0.5f, ri = std::max(0.0f, r - t * 0.5f);
    int y0 = int(std::floor(cy - ro)), y1 = int(std::ceil(cy + ro));
    for (int y = y0; y <= y1; y++) {
        float dy = (y + 0.5f) - cy;
        if (std::fabs(dy) >= ro) continue;
        float ho = std::sqrt(ro * ro - dy * dy);
        if (std::fabs(dy) >= ri) {
            span(s, y, cx - ho, cx + ho, color, alpha);
        } else {
            float hi = std::sqrt(ri * ri - dy * dy);
            span(s, y, cx - ho, cx - hi, color, alpha);
            span(s, y, cx + hi, cx + ho, color, alpha);
        }
    }
}

void verticalGradient(const Surface& s, uint32_t top, uint32_t bottom) {
    for (int y = 0; y < s.height; y++) {
        uint32_t c = mix(top, bottom, y * 256 / std::max(1, s.height - 1));
        uint32_t* row = s.pixels + size_t(y) * s.pitch;
        std::fill(row, row + s.width, c);
    }
}

void darken(const Surface& s, int alpha) {
    const uint32_t keep = uint32_t(256 - alpha);
    auto work = [&](int ya, int yb) {
        for (int y = ya; y < yb; y++) {
            uint32_t* row = s.pixels + size_t(y) * s.pitch;
            for (int x = 0; x < s.width; x++) {
                uint32_t p = row[x];
                uint32_t rb = ((p & 0x00FF00FFu) * keep >> 8) & 0x00FF00FFu;
                uint32_t g = ((p & 0x0000FF00u) * keep >> 8) & 0x0000FF00u;
                row[x] = 0xFF000000u | rb | g;
            }
        }
    };
    std::thread t1(work, 0, s.height / 2);
    work(s.height / 2, s.height);
    t1.join();
}

// ---------------------------------------------------------------------------
// Bild skalieren

static inline uint32_t lerpPacked(uint32_t a, uint32_t b, uint32_t w) {
    const uint32_t iw = 256 - w;
    const uint32_t rb = (((a & 0x00FF00FFu) * iw + (b & 0x00FF00FFu) * w) >> 8) & 0x00FF00FFu;
    const uint32_t g = (((a & 0x0000FF00u) * iw + (b & 0x0000FF00u) * w) >> 8) & 0x0000FF00u;
    return 0xFF000000u | rb | g;
}

void upscale4x(const Surface& dst, const uint32_t* src, int sw, int sh) {
    // Gewichte der vier Zielpixel zwischen zwei Quellpixeln (bilinear, Pixelmitten).
    static const int kOff[4] = {-1, -1, 0, 0};
    static const uint32_t kW[4] = {160, 224, 32, 96};
    const int dw = std::min(dst.width, sw * 4), dh = std::min(dst.height, sh * 4);
    std::vector<uint32_t> wide(size_t(sh) * sw * 4);
    for (int r = 0; r < sh; r++) {
        const uint32_t* in = src + size_t(r) * sw;
        uint32_t* out = wide.data() + size_t(r) * sw * 4;
        for (int i = 0; i < sw; i++)
            for (int k = 0; k < 4; k++) {
                const int a = std::max(0, std::min(sw - 1, i + kOff[k]));
                const int b = std::max(0, std::min(sw - 1, a + 1));
                *out++ = lerpPacked(in[a], in[b], kW[k]);
            }
    }
    auto rows = [&](int y0, int y1) {
        for (int y = y0; y < y1; y++) {
            const int i = y / 4, k = y % 4;
            const int a = std::max(0, std::min(sh - 1, i + kOff[k]));
            const int b = std::max(0, std::min(sh - 1, a + 1));
            const uint32_t* ra = wide.data() + size_t(a) * sw * 4;
            const uint32_t* rb = wide.data() + size_t(b) * sw * 4;
            uint32_t* out = dst.pixels + size_t(y) * dst.pitch;
            const uint32_t w = kW[k];
            for (int x = 0; x < dw; x++) out[x] = lerpPacked(ra[x], rb[x], w);
        }
    };
    std::thread t(rows, 0, dh / 2);
    rows(dh / 2, dh);
    t.join();
}

void drawFrame(const Surface& dst, const Frame& frame, DisplayMode mode) {
    const int sw = frame.width, sh = frame.height;
    if (sw <= 0 || sh <= 0 || frame.rgb.size() < size_t(sw) * sh * 3) {
        fillRect(dst, 0, 0, dst.width, dst.height, 0xFF000000u);
        return;
    }

    // Quellausschnitt (in Quellpixeln) und Zielrechteck bestimmen.
    double srcX = 0, srcY = 0, srcW = sw, srcH = sh;
    int dw = dst.width, dh = dst.height, ox = 0, oy = 0;
    if (mode == DisplayMode::Fit) {
        dh = int(int64_t(sh) * dw / sw);
        if (dh > dst.height) {
            dh = dst.height;
            dw = int(int64_t(sw) * dh / sh);
        }
        dw = std::max(1, dw);
        dh = std::max(1, dh);
        ox = (dst.width - dw) / 2;
        oy = (dst.height - dh) / 2;
    } else if (mode == DisplayMode::Fill) {
        double scale = std::max(double(dst.width) / sw, double(dst.height) / sh);
        srcW = dst.width / scale;
        srcH = dst.height / scale;
        srcX = (sw - srcW) / 2;
        srcY = (sh - srcH) / 2;
    }

    if (oy > 0) {
        fillRect(dst, 0, 0, dst.width, oy, 0xFF000000u);
        fillRect(dst, 0, oy + dh, dst.width, dst.height - (oy + dh), 0xFF000000u);
    }
    if (ox > 0) {
        fillRect(dst, 0, oy, ox, dh, 0xFF000000u);
        fillRect(dst, ox + dw, oy, dst.width - (ox + dw), dh, 0xFF000000u);
    }

    std::vector<int> xs0(dw), xs1(dw);
    std::vector<uint16_t> xf(dw);
    for (int x = 0; x < dw; x++) {
        double fx = srcX + (x + 0.5) * srcW / dw - 0.5;
        if (fx < 0) fx = 0;
        int ix = int(fx);
        int f = int((fx - ix) * 256);
        if (ix >= sw - 1) {
            ix = sw - 1;
            f = 0;
        }
        xs0[x] = ix * 3;
        xs1[x] = std::min(ix + 1, sw - 1) * 3;
        xf[x] = uint16_t(f);
    }

    const uint8_t* src = frame.rgb.data();
    const size_t stride = size_t(sw) * 3;
    const int* tx0 = xs0.data();
    const int* tx1 = xs1.data();
    const uint16_t* tf = xf.data();

    auto rows = [=](int yBegin, int yEnd) {
        for (int y = yBegin; y < yEnd; y++) {
            double fy = srcY + (y + 0.5) * srcH / dh - 0.5;
            if (fy < 0) fy = 0;
            int iy = int(fy);
            uint32_t wy = uint32_t((fy - iy) * 256);
            if (iy >= sh - 1) {
                iy = sh - 1;
                wy = 0;
            }
            const uint8_t* r0 = src + size_t(iy) * stride;
            const uint8_t* r1 = (iy + 1 < sh) ? r0 + stride : r0;
            const uint32_t wy0 = 256 - wy;
            uint32_t* out = dst.pixels + size_t(oy + y) * dst.pitch + ox;
            for (int x = 0; x < dw; x++) {
                const uint32_t wx1 = tf[x], wx0 = 256 - wx1;
                const uint8_t* a = r0 + tx0[x];
                const uint8_t* b = r0 + tx1[x];
                const uint8_t* c = r1 + tx0[x];
                const uint8_t* d = r1 + tx1[x];
                uint32_t rr = ((a[0] * wx0 + b[0] * wx1) * wy0 + (c[0] * wx0 + d[0] * wx1) * wy) >> 16;
                uint32_t gg = ((a[1] * wx0 + b[1] * wx1) * wy0 + (c[1] * wx0 + d[1] * wx1) * wy) >> 16;
                uint32_t bb = ((a[2] * wx0 + b[2] * wx1) * wy0 + (c[2] * wx0 + d[2] * wx1) * wy) >> 16;
                out[x] = 0xFF000000u | (rr << 16) | (gg << 8) | bb;
            }
        }
    };

    constexpr int kThreads = 4;
    std::thread workers[kThreads - 1];
    for (int t = 1; t < kThreads; t++) workers[t - 1] = std::thread(rows, dh * t / kThreads, dh * (t + 1) / kThreads);
    rows(0, dh / kThreads);
    for (auto& w : workers) w.join();
}

// ---------------------------------------------------------------------------
// Text

std::vector<uint32_t> decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp;
        int len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; len = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; len = 3; }
        else if ((c >> 3) == 30) { cp = c & 0x07; len = 4; }
        else { out.push_back('?'); i++; continue; }
        if (i + len > s.size()) break;
        for (int k = 1; k < len; k++) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += len;
    }
    return out;
}

bool Font::load(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0) {
        fclose(f);
        return false;
    }
    data_.resize(size_t(size));
    size_t got = fread(data_.data(), 1, data_.size(), f);
    fclose(f);
    auto* info = new stbtt_fontinfo;
    if (got != data_.size() || !stbtt_InitFont(info, data_.data(), stbtt_GetFontOffsetForIndex(data_.data(), 0))) {
        delete info;
        data_.clear();
        return false;
    }
    info_ = info;
    return true;
}

int Font::ascent(int px) {
    auto* info = static_cast<stbtt_fontinfo*>(info_);
    int asc, desc, gap;
    stbtt_GetFontVMetrics(info, &asc, &desc, &gap);
    return int(std::lround(asc * stbtt_ScaleForPixelHeight(info, float(px))));
}

const Font::Glyph& Font::glyph(uint32_t cp, int px) {
    uint64_t key = (uint64_t(px) << 32) | cp;
    auto it = cache_.find(key);
    if (it != cache_.end()) return it->second;

    auto* info = static_cast<stbtt_fontinfo*>(info_);
    Glyph g;
    float scale = stbtt_ScaleForPixelHeight(info, float(px));
    int adv, lsb;
    stbtt_GetCodepointHMetrics(info, int(cp), &adv, &lsb);
    g.advance = int(std::lround(adv * scale));
    unsigned char* bmp = stbtt_GetCodepointBitmap(info, 0, scale, int(cp), &g.w, &g.h, &g.xoff, &g.yoff);
    if (bmp) {
        g.bitmap.assign(bmp, bmp + size_t(g.w) * g.h);
        stbtt_FreeBitmap(bmp, nullptr);
    }
    return cache_.emplace(key, std::move(g)).first->second;
}

int Font::measure(const std::string& utf8, int px) {
    if (!loaded()) return int(utf8.size()) * px / 2;
    int w = 0;
    for (uint32_t cp : decodeUtf8(utf8)) w += glyph(cp, px).advance;
    return w;
}

int Font::draw(const Surface& s, int x, int y, const std::string& utf8, int px, uint32_t color, int alpha) {
    if (!loaded()) return 0;
    const int base = y + ascent(px);
    int pen = x;
    for (uint32_t cp : decodeUtf8(utf8)) {
        const Glyph& g = glyph(cp, px);
        const int gx = pen + g.xoff, gy = base + g.yoff;
        for (int row = 0; row < g.h; row++) {
            int yy = gy + row;
            if (yy < 0 || yy >= s.height) continue;
            uint32_t* out = s.pixels + size_t(yy) * s.pitch;
            const uint8_t* src = g.bitmap.data() + size_t(row) * g.w;
            for (int col = 0; col < g.w; col++) {
                int xx = gx + col;
                if (xx < 0 || xx >= s.width || !src[col]) continue;
                out[xx] = blendPixel(out[xx], color, src[col] * alpha / 255);
            }
        }
        pen += g.advance;
    }
    return pen - x;
}

int Font::drawCentered(const Surface& s, int cx, int y, const std::string& utf8, int px, uint32_t color, int alpha) {
    int w = measure(utf8, px);
    draw(s, cx - w / 2, y, utf8, px, color, alpha);
    return w;
}

}  // namespace psshare
