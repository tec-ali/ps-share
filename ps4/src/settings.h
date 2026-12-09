// Einstellungen der PS4-App, gespeichert als einfache INI-Datei.
#pragma once

#include <string>

namespace psshare {

enum class DisplayMode { Fit = 0, Fill = 1, Stretch = 2 };

struct Settings {
    int theme = 0;                          // Index in themes()
    DisplayMode displayMode = DisplayMode::Fit;
    int streamRes = 0;                      // 0 = Handy entscheidet, sonst Index in streamResolutions()
    bool showStats = false;                 // FPS-Anzeige beim Spiegeln
    bool animations = true;

    // Fernverbindung ueber Relay-Server
    bool relayEnabled = false;
    std::string relayHost;                  // z. B. "relay.example.com" oder "203.0.113.7"
    int relayPort = 9989;
    std::string code;                       // Kopplungscode (6 Ziffern)

    bool load(const std::string& path);
    bool save(const std::string& path) const;
    void ensureCode();
    void newCode();
};

struct StreamResolution {
    const char* label;
    int width;
    int height;
};

// Index 0 = "Automatisch" (0x0)
const StreamResolution* streamResolutions(int* count);

}  // namespace psshare
