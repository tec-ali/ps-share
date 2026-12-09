// Software-Renderer: zeichnet gespiegelte Bilder und den Statusbildschirm
// in einen 32-Bit-Framebuffer (Pixel = 0xAARRGGBB).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mirror_server.h"

namespace psshare {

struct Surface {
    uint32_t* pixels = nullptr;
    int width = 0;
    int height = 0;
    int pitch = 0;  // in Pixeln
};

// Skaliert das Bild bilinear (Seitenverhaeltnis bleibt erhalten) und fuellt
// den Rest schwarz.
void drawFrameFit(const Surface& dst, const Frame& frame);

void fillRect(const Surface& dst, int x, int y, int w, int h, uint32_t color);

// Text mit eingebauter 8x8-Bitmapschrift (nur ASCII), scale = Vergroesserung.
void drawText(const Surface& dst, int x, int y, const std::string& text, int scale, uint32_t color);
int textWidth(const std::string& text, int scale);

struct StatusScreenInfo {
    std::string ipAddress;   // leer = unbekannt
    uint16_t port = kDefaultPort;
    std::string message;     // z.B. "Warte auf iPhone ..."
};

void drawStatusScreen(const Surface& dst, const StatusScreenInfo& info);

}  // namespace psshare
