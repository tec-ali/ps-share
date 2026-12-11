// Kleine Software-Grafikbibliothek: Rechtecke mit runden Ecken, Kreise,
// Verlaeufe, Alpha-Blending, Bildskalierung und TrueType-Text.
// Pixel-Format: 0xAARRGGBB (Alpha wird beim Anzeigen ignoriert).
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "mirror_server.h"
#include "settings.h"

namespace psshare {

struct Surface {
    uint32_t* pixels = nullptr;
    int width = 0;
    int height = 0;
    int pitch = 0;  // in Pixeln
};

inline uint32_t rgb(uint32_t hex) { return 0xFF000000u | hex; }
uint32_t mix(uint32_t a, uint32_t b, int t256);  // t=0 -> a, t=256 -> b

void fillRect(const Surface& s, int x, int y, int w, int h, uint32_t color);
void blendRect(const Surface& s, int x, int y, int w, int h, uint32_t color, int alpha);
void roundRect(const Surface& s, int x, int y, int w, int h, int radius, uint32_t color, int alpha = 255);
void roundRectOutline(const Surface& s, int x, int y, int w, int h, int radius, int thickness, uint32_t color,
                      int alpha = 255);
void circle(const Surface& s, float cx, float cy, float r, uint32_t color, int alpha = 255);
void ring(const Surface& s, float cx, float cy, float r, float thickness, uint32_t color, int alpha = 255);
void verticalGradient(const Surface& s, uint32_t top, uint32_t bottom);
void darken(const Surface& s, int alpha);  // ganze Flaeche abdunkeln

// Vergroessert ein kleines Bild (0xFFRRGGBB) weich um genau Faktor 4 (dst = 4x src).
void upscale4x(const Surface& dst, const uint32_t* src, int sw, int sh);

// Zeichnet ein Bild bildschirmfuellend (bilinear, mehrere Threads).
void drawFrame(const Surface& dst, const Frame& frame, DisplayMode mode);

class Font {
public:
    bool load(const std::string& path);
    bool loaded() const { return !data_.empty(); }

    // y = Oberkante der Zeile. Gibt die Breite zurueck.
    int draw(const Surface& s, int x, int y, const std::string& utf8, int px, uint32_t color, int alpha = 255);
    int measure(const std::string& utf8, int px);
    int drawCentered(const Surface& s, int cx, int y, const std::string& utf8, int px, uint32_t color,
                     int alpha = 255);

private:
    struct Glyph {
        int w = 0, h = 0, xoff = 0, yoff = 0, advance = 0;
        std::vector<uint8_t> bitmap;
    };
    const Glyph& glyph(uint32_t codepoint, int px);
    int ascent(int px);

    std::vector<uint8_t> data_;
    void* info_ = nullptr;  // stbtt_fontinfo
    std::unordered_map<uint64_t, Glyph> cache_;
};

std::vector<uint32_t> decodeUtf8(const std::string& s);

}  // namespace psshare
