// Benutzeroberflaeche der PS4-App: Startbildschirm, Spiegelansicht,
// Menue (Optionen-Taste) und Bildschirmtastatur.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gfx.h"
#include "mirror_server.h"
#include "settings.h"

namespace psshare {

enum class Button { Up, Down, Left, Right, Cross, Circle, Square, Triangle, Options, L1, R1 };

struct Theme {
    const char* name;
    uint32_t bgTop, bgBottom;
    uint32_t accent, accent2;
    uint32_t text, textDim;
    uint32_t card;
    int cardAlpha;
};

const Theme* themes(int* count);

class Ui {
public:
    Ui(Settings& settings, MirrorServer& server, Font& font);

    // Wird aufgerufen, wenn der Benutzer Einstellungen aendert.
    std::function<void()> onSettingsChanged;

    void setIpAddress(const std::string& ip) {
        if (ip != ip_) homeBackdropValid_ = false;
        ip_ = ip;
    }
    void setPort(uint16_t port) { port_ = port; }
    void input(Button b);

    // Zeichnet ein Bild. `now` in Sekunden. Gibt false zurueck, wenn sich seit
    // dem letzten Aufruf nichts geaendert hat (dann muss nicht geflippt werden).
    bool render(const Surface& s, double now);

    bool menuOpen() const { return menuOpen_; }

private:
    enum class Item { Theme, DisplayMode, StreamRes, Stats, Animations, Remote, RelayServer, NewCode, Close };

    const Theme& theme() const;
    void drawBackground(const Surface& s, double t);
    void drawHome(const Surface& s, double t, const ServerStatus& st);
    void drawMirror(const Surface& s, double t, const ServerStatus& st, const Frame* frame);
    void drawMenu(const Surface& s, double t);
    void drawKeyboard(const Surface& s, double t);
    void drawToast(const Surface& s, double t);
    void drawStats(const Surface& s, const ServerStatus& st, const Frame* frame, double t);
    void drawHintBar(const Surface& s, const std::vector<std::pair<std::string, std::string>>& hints, int y);
    void drawButtonGlyph(const Surface& s, int cx, int cy, const std::string& which);
    void drawLogo(const Surface& s, int cx, int cy, double t, int alpha);

    void changeItem(Item item, int dir);
    void activateItem(Item item);
    std::string itemLabel(Item item) const;
    std::string itemValue(Item item) const;
    std::vector<Item> visibleItems() const;
    void toast(const std::string& msg, double now);
    void keyboardType(int row, int col);
    void applyKeyboard();
    void changed();

    Settings& settings_;
    MirrorServer& server_;
    Font& font_;
    std::string ip_;
    uint16_t port_ = kDefaultPort;

    double now_ = 0;
    bool forceRedraw_ = true;

    // Menue
    bool menuOpen_ = false;
    double menuAnimStart_ = -10;  // fuer Einblenden
    int menuIndex_ = 0;
    float highlightY_ = 0;
    bool highlightMoving_ = false;
    double lastMenuDraw_ = 0;

    // Tastatur
    bool keyboardOpen_ = false;
    std::string keyboardText_;
    int kbRow_ = 0, kbCol_ = 0;

    // Toast
    std::string toastMsg_;
    double toastStart_ = -10;

    // Spiegeln
    bool wasConnected_ = false;
    double connectTime_ = -10;
    uint64_t lastSeq_ = 0;
    uint64_t lastStatusGen_ = ~0ull;
    std::vector<uint32_t> bgCache_;   // animierter Hintergrund (15x/s, klein berechnet + hochskaliert)
    std::vector<uint32_t> bgSmall_;
    double bgTime_ = -10;
    int bgTheme_ = -1;
    bool bgAnimated_ = true;
    std::vector<uint32_t> homeBackdrop_;  // abgedunkelter Startbildschirm hinter dem Menue
    bool homeBackdropValid_ = false;
    std::vector<uint32_t> backdrop_;  // abgedunkeltes Standbild hinter dem Menue
    uint64_t backdropSeq_ = ~0ull;
    int backdropTheme_ = -1;
    double fpsWindowStart_ = 0;
    uint64_t fpsWindowFrames_ = 0;
    double fps_ = 0;
    uint64_t lastBytes_ = 0;
    double mbps_ = 0;
};

}  // namespace psshare
