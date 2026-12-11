#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace psshare {

namespace {

constexpr double kPi = 3.14159265358979;

const char* kKeyboardRows[] = {"1234567890", "qwertzuiop", "asdfghjkl-", "yxcvbnm.:_"};
constexpr int kKeyboardTextRows = 4;
const char* kKeyboardActions[] = {"Löschen", "Leeren", "Fertig"};

double easeOut(double x) {
    x = std::max(0.0, std::min(1.0, x));
    return 1 - (1 - x) * (1 - x) * (1 - x);
}

std::string formatCode(const std::string& code) {
    if (code.size() == 6) return code.substr(0, 3) + " " + code.substr(3);
    return code;
}

}  // namespace

const Theme* themes(int* count) {
    static const Theme list[] = {
        {"Ozean", 0x0A1428, 0x10325E, 0x3FA9F5, 0x7B61FF, 0xFFFFFF, 0xA9B8D0, 0x16233D, 200},
        {"Sonnenuntergang", 0x22091F, 0x6E2236, 0xFF8A4C, 0xFF4F8B, 0xFFFFFF, 0xF0C4C4, 0x331329, 200},
        {"Wald", 0x07170F, 0x184530, 0x4CD98A, 0xB6F36B, 0xFFFFFF, 0xB3D6C2, 0x0F2A1E, 200},
        {"Neon", 0x0B0220, 0x290A4D, 0xFF2ED1, 0x00F0FF, 0xFFFFFF, 0xC9B6F0, 0x1A0B35, 210},
        {"Mitternacht", 0x050507, 0x1B1B24, 0xE5E5EA, 0x8E8E93, 0xFFFFFF, 0x9A9AA5, 0x15151C, 220},
        {"Hell", 0xF3F6FB, 0xD5E0F1, 0x2F6FEB, 0x8B5CF6, 0x0F172A, 0x4B5875, 0xFFFFFF, 225},
    };
    if (count) *count = int(sizeof(list) / sizeof(list[0]));
    return list;
}

Ui::Ui(Settings& settings, MirrorServer& server, Font& font) : settings_(settings), server_(server), font_(font) {}

const Theme& Ui::theme() const {
    int n = 0;
    const Theme* t = themes(&n);
    return t[std::max(0, std::min(n - 1, settings_.theme))];
}

void Ui::changed() {
    forceRedraw_ = true;
    homeBackdropValid_ = false;
    if (onSettingsChanged) onSettingsChanged();
}

void Ui::toast(const std::string& msg, double now) {
    toastMsg_ = msg;
    toastStart_ = now;
}

// ---------------------------------------------------------------------------
// Eingabe

std::vector<Ui::Item> Ui::visibleItems() const {
    std::vector<Item> items = {Item::Theme, Item::DisplayMode, Item::StreamRes, Item::Stats, Item::Animations,
                               Item::Remote};
    if (settings_.relayEnabled) {
        items.push_back(Item::RelayServer);
        items.push_back(Item::NewCode);
    }
    items.push_back(Item::Close);
    return items;
}

void Ui::input(Button b) {
    forceRedraw_ = true;

    if (keyboardOpen_) {
        const int rows = kKeyboardTextRows + 1;
        auto rowLen = [&](int r) { return r < kKeyboardTextRows ? int(strlen(kKeyboardRows[r])) : 3; };
        switch (b) {
            case Button::Up: kbRow_ = (kbRow_ + rows - 1) % rows; kbCol_ = std::min(kbCol_, rowLen(kbRow_) - 1); break;
            case Button::Down: kbRow_ = (kbRow_ + 1) % rows; kbCol_ = std::min(kbCol_, rowLen(kbRow_) - 1); break;
            case Button::Left: kbCol_ = (kbCol_ + rowLen(kbRow_) - 1) % rowLen(kbRow_); break;
            case Button::Right: kbCol_ = (kbCol_ + 1) % rowLen(kbRow_); break;
            case Button::Cross: keyboardType(kbRow_, kbCol_); break;
            case Button::Square: if (!keyboardText_.empty()) keyboardText_.pop_back(); break;
            case Button::Options: applyKeyboard(); break;
            case Button::Circle: keyboardOpen_ = false; break;
            default: break;
        }
        return;
    }

    if (!menuOpen_) {
        if (b == Button::Options || b == Button::Triangle) {
            menuOpen_ = true;
            menuAnimStart_ = now_;
            menuIndex_ = 0;
            backdropSeq_ = ~0ull;
            homeBackdropValid_ = false;
            lastMenuDraw_ = now_;
        }
        return;
    }

    auto items = visibleItems();
    menuIndex_ = std::min(menuIndex_, int(items.size()) - 1);
    switch (b) {
        case Button::Up: menuIndex_ = (menuIndex_ + int(items.size()) - 1) % int(items.size()); break;
        case Button::Down: menuIndex_ = (menuIndex_ + 1) % int(items.size()); break;
        case Button::Left: changeItem(items[menuIndex_], -1); break;
        case Button::Right: changeItem(items[menuIndex_], +1); break;
        case Button::Cross: activateItem(items[menuIndex_]); break;
        case Button::Circle:
        case Button::Options:
        case Button::Triangle: menuOpen_ = false; break;
        default: break;
    }
}

void Ui::changeItem(Item item, int dir) {
    int n = 0;
    switch (item) {
        case Item::Theme:
            themes(&n);
            settings_.theme = (settings_.theme + n + dir) % n;
            backdropSeq_ = ~0ull;
            break;
        case Item::DisplayMode:
            settings_.displayMode = DisplayMode((int(settings_.displayMode) + 3 + dir) % 3);
            backdropSeq_ = ~0ull;
            break;
        case Item::StreamRes:
            streamResolutions(&n);
            settings_.streamRes = (settings_.streamRes + n + dir) % n;
            break;
        case Item::Stats: settings_.showStats = !settings_.showStats; break;
        case Item::Animations: settings_.animations = !settings_.animations; break;
        case Item::Remote: settings_.relayEnabled = !settings_.relayEnabled; break;
        default: return;
    }
    changed();
}

void Ui::activateItem(Item item) {
    switch (item) {
        case Item::RelayServer:
            keyboardOpen_ = true;
            keyboardText_ = settings_.relayHost;
            if (!keyboardText_.empty() && settings_.relayPort != 9989)
                keyboardText_ += ":" + std::to_string(settings_.relayPort);
            kbRow_ = 1;
            kbCol_ = 0;
            break;
        case Item::NewCode:
            settings_.newCode();
            toast("Neuer Code: " + formatCode(settings_.code), now_);
            changed();
            break;
        case Item::Close: menuOpen_ = false; break;
        default: changeItem(item, +1); break;
    }
}

void Ui::keyboardType(int row, int col) {
    if (row < kKeyboardTextRows) {
        if (keyboardText_.size() < 60) keyboardText_ += kKeyboardRows[row][col];
        return;
    }
    if (col == 0 && !keyboardText_.empty()) keyboardText_.pop_back();
    if (col == 1) keyboardText_.clear();
    if (col == 2) applyKeyboard();
}

void Ui::applyKeyboard() {
    std::string text = keyboardText_;
    int port = 9989;
    size_t colon = text.rfind(':');
    if (colon != std::string::npos) {
        int p = atoi(text.c_str() + colon + 1);
        if (p > 0 && p < 65536) port = p;
        text = text.substr(0, colon);
    }
    settings_.relayHost = text;
    settings_.relayPort = port;
    keyboardOpen_ = false;
    toast(text.empty() ? "Relay-Server entfernt" : "Relay-Server gespeichert", now_);
    changed();
}

std::string Ui::itemLabel(Item item) const {
    switch (item) {
        case Item::Theme: return "Thema";
        case Item::DisplayMode: return "Bildmodus";
        case Item::StreamRes: return "Stream-Auflösung";
        case Item::Stats: return "Statistik anzeigen";
        case Item::Animations: return "Animationen";
        case Item::Remote: return "Fernverbindung";
        case Item::RelayServer: return "Relay-Server";
        case Item::NewCode: return "Neuen Code erzeugen";
        case Item::Close: return "Schließen";
    }
    return "";
}

std::string Ui::itemValue(Item item) const {
    int n = 0;
    switch (item) {
        case Item::Theme: return theme().name;
        case Item::DisplayMode: {
            const char* names[] = {"Einpassen", "Ausfüllen", "Strecken"};
            return names[int(settings_.displayMode)];
        }
        case Item::StreamRes: return streamResolutions(&n)[settings_.streamRes].label;
        case Item::Stats: return settings_.showStats ? "An" : "Aus";
        case Item::Animations: return settings_.animations ? "An" : "Aus";
        case Item::Remote: return settings_.relayEnabled ? "An" : "Aus";
        case Item::RelayServer:
            if (settings_.relayHost.empty()) return "nicht gesetzt";
            return settings_.relayPort == 9989 ? settings_.relayHost
                                               : settings_.relayHost + ":" + std::to_string(settings_.relayPort);
        case Item::NewCode: return formatCode(settings_.code);
        case Item::Close: return "";
    }
    return "";
}

// ---------------------------------------------------------------------------
// Zeichnen

bool Ui::render(const Surface& s, double now) {
    now_ = now;
    const ServerStatus st = server_.status();
    auto frame = server_.latestFrame();
    const bool connected = st.clientConnected;

    if (connected != wasConnected_) {
        if (connected) {
            connectTime_ = now;
            toast(st.clientIsRemote ? "Verbunden über Fernverbindung" : "Verbunden mit " + st.clientAddress, now);
            fpsWindowStart_ = now;
            fpsWindowFrames_ = st.framesDecoded;
            lastBytes_ = st.bytesReceived;
        } else {
            toast("Verbindung getrennt", now);
        }
        wasConnected_ = connected;
        forceRedraw_ = true;
    }

    // FPS und Datenrate messen
    if (connected && now - fpsWindowStart_ >= 1.0) {
        fps_ = double(st.framesDecoded - fpsWindowFrames_) / (now - fpsWindowStart_);
        mbps_ = double(st.bytesReceived - lastBytes_) * 8.0 / 1e6 / (now - fpsWindowStart_);
        fpsWindowStart_ = now;
        fpsWindowFrames_ = st.framesDecoded;
        lastBytes_ = st.bytesReceived;
        if (settings_.showStats) forceRedraw_ = true;
    }

    const bool newFrame = frame && frame->seq != lastSeq_;
    const bool statusChanged = server_.statusGeneration() != lastStatusGen_;
    const bool toastActive = now - toastStart_ < 3.5;
    const bool fading = connected && now - connectTime_ < 0.5;
    // Hinter dem Menue steht ein Standbild – neu zeichnen nur, solange sich etwas bewegt.
    const bool menuAnimating = (menuOpen_ || keyboardOpen_) &&
                               (now - menuAnimStart_ < 0.4 || highlightMoving_ || (keyboardOpen_ && settings_.animations));
    if (statusChanged) homeBackdropValid_ = false;
    const bool homeAnimating = !connected && settings_.animations && !menuOpen_;

    if (!(forceRedraw_ || newFrame || statusChanged || toastActive || fading || menuAnimating || homeAnimating)) {
        return false;
    }
    forceRedraw_ = toastActive;  // ein Bild nach Ende des Toasts noch zeichnen
    lastStatusGen_ = server_.statusGeneration();
    if (frame) lastSeq_ = frame->seq;

    if (connected && frame) {
        drawMirror(s, now, st, frame.get());
    } else {
        if (menuOpen_) {
            const size_t n = size_t(s.pitch) * s.height;
            if (!homeBackdropValid_ || homeBackdrop_.size() != n) {
                drawHome(s, now, st);
                darken(s, 120);
                homeBackdrop_.assign(s.pixels, s.pixels + n);
                homeBackdropValid_ = true;
            } else {
                std::copy(homeBackdrop_.begin(), homeBackdrop_.end(), s.pixels);
            }
        } else {
            drawHome(s, now, st);
        }
    }
    if (menuOpen_) drawMenu(s, now);
    if (keyboardOpen_) drawKeyboard(s, now);
    drawToast(s, now);
    return true;
}

void Ui::drawBackground(const Surface& s, double t) {
    const Theme& th = theme();
    const size_t n = size_t(s.pitch) * s.height;
    const bool valid = bgCache_.size() == n && bgTheme_ == settings_.theme && bgAnimated_ == settings_.animations;
    if (!valid || (settings_.animations && t - bgTime_ >= 1.0 / 15)) {
        bgTime_ = t;
        bgTheme_ = settings_.theme;
        bgAnimated_ = settings_.animations;
        if (!settings_.animations) t = 0;
        // Weiche Lichtflecken in kleiner Aufloesung berechnen (ein Sechzehntel der
        // Pixel) und danach weich hochskalieren – sieht gleich aus, kostet kaum CPU.
        const int W = 480, H = 270;
        bgSmall_.resize(size_t(W) * H);
        struct Blob { float x, y, r, sx, sy, phase; bool second; } blobs[] = {
            {0.18f, 0.25f, 0.30f, 0.07f, 0.05f, 0.0f, false},
            {0.82f, 0.70f, 0.34f, 0.06f, 0.08f, 2.1f, true},
            {0.60f, 0.15f, 0.22f, 0.09f, 0.04f, 4.2f, true},
        };
        struct Placed { float cx, cy, invR2, r, g, b; } placed[3];
        for (int k = 0; k < 3; k++) {
            const Blob& b = blobs[k];
            const float r = H * b.r;
            const uint32_t c = b.second ? th.accent2 : th.accent;
            placed[k] = {W * (b.x + b.sx * float(std::sin(t * 0.25 + b.phase))),
                         H * (b.y + b.sy * float(std::cos(t * 0.21 + b.phase))), 1.0f / (r * r),
                         float((c >> 16) & 0xFF), float((c >> 8) & 0xFF), float(c & 0xFF)};
        }
        uint32_t* out = bgSmall_.data();
        for (int y = 0; y < H; y++) {
            const uint32_t base = mix(rgb(th.bgTop), rgb(th.bgBottom), y * 256 / (H - 1));
            const float br = float((base >> 16) & 0xFF), bgc = float((base >> 8) & 0xFF), bb = float(base & 0xFF);
            for (int x = 0; x < W; x++) {
                float r = br, g = bgc, b = bb;
                for (const Placed& p : placed) {
                    const float dx = x + 0.5f - p.cx, dy = y + 0.5f - p.cy;
                    const float d2 = (dx * dx + dy * dy) * p.invR2;
                    if (d2 >= 1.0f) continue;
                    const float w = 0.17f * (1.0f - std::sqrt(d2));
                    r += (p.r - r) * w;
                    g += (p.g - g) * w;
                    b += (p.b - b) * w;
                }
                *out++ = 0xFF000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
            }
        }
        bgCache_.resize(n);
        upscale4x(Surface{bgCache_.data(), s.width, s.height, s.pitch}, bgSmall_.data(), W, H);
    }
    std::copy(bgCache_.begin(), bgCache_.end(), s.pixels);
}

void Ui::drawLogo(const Surface& s, int cx, int cy, double t, int alpha) {
    const Theme& th = theme();
    if (!settings_.animations) t = 0.6;
    // pulsierende Ringe
    for (int i = 0; i < 3; i++) {
        double p = std::fmod(t * 0.45 + i / 3.0, 1.0);
        float r = float(95 + p * 170);
        int a = int((1 - p) * 90 * alpha / 255);
        ring(s, float(cx), float(cy), r, 4, rgb(th.accent), a);
    }
    circle(s, float(cx), float(cy), 92, rgb(th.accent), alpha);
    circle(s, float(cx), float(cy), 92, rgb(th.accent2), alpha * int(60 + 40 * std::sin(t * 1.3)) / 255);
    // Handy-Symbol
    const uint32_t white = rgb(0xFFFFFF);
    roundRect(s, cx - 30, cy - 52, 60, 104, 14, white, alpha);
    roundRect(s, cx - 23, cy - 40, 46, 74, 5, rgb(th.accent), alpha);
    circle(s, float(cx), float(cy + 43), 4.5f, rgb(th.accent), alpha);
}

void Ui::drawHome(const Surface& s, double t, const ServerStatus& st) {
    const Theme& th = theme();
    drawBackground(s, t);

    const int cx = s.width / 2;
    const double intro = settings_.animations ? easeOut(t / 0.8) : 1.0;
    const int fade = int(255 * intro);
    const int lift = int((1 - intro) * 40);

    drawLogo(s, cx, 270 + lift, t, fade);
    font_.drawCentered(s, cx, 400 + lift, "PS-Share", 96, rgb(th.text), fade);

    std::string waiting = "Warte auf dein Handy";
    int dots = settings_.animations ? int(t * 2.5) % 4 : 3;
    int ww = font_.measure(waiting, 38);
    font_.draw(s, cx - ww / 2, 520 + lift, waiting + std::string(size_t(dots), '.'), 38, rgb(th.accent), fade);

    // Zwei Karten: lokal und Fernverbindung
    const int cardW = 640, cardH = 250, gap = 50, top = 620 + lift;
    const int x1 = cx - cardW - gap / 2, x2 = cx + gap / 2;
    const uint32_t card = rgb(th.card);

    roundRect(s, x1, top, cardW, cardH, 28, card, th.cardAlpha * fade / 255);
    roundRectOutline(s, x1, top, cardW, cardH, 28, 2, rgb(th.accent), 70 * fade / 255);
    font_.draw(s, x1 + 40, top + 32, "IM SELBEN NETZWERK", 26, rgb(th.accent), fade);
    font_.draw(s, x1 + 40, top + 78, ip_.empty() ? "IP wird ermittelt…" : ip_, 64, rgb(th.text), fade);
    font_.draw(s, x1 + 40, top + 176, "Port " + std::to_string(port_) + "  ·  In der App „PS4 suchen“", 26,
               rgb(th.textDim), fade);

    roundRect(s, x2, top, cardW, cardH, 28, card, th.cardAlpha * fade / 255);
    roundRectOutline(s, x2, top, cardW, cardH, 28, 2, rgb(th.accent2), 70 * fade / 255);
    font_.draw(s, x2 + 40, top + 32, "VON ÜBERALL  ·  FERNVERBINDUNG", 26, rgb(th.accent2), fade);
    if (!settings_.relayEnabled) {
        font_.draw(s, x2 + 40, top + 78, "Aus", 64, rgb(th.textDim), fade);
        font_.draw(s, x2 + 40, top + 176, "Im Menü einschalten (OPTIONS)", 26, rgb(th.textDim), fade);
    } else if (settings_.relayHost.empty()) {
        font_.draw(s, x2 + 40, top + 78, formatCode(settings_.code), 64, rgb(th.text), fade);
        font_.draw(s, x2 + 40, top + 176, "Bitte im Menü einen Relay-Server eintragen", 26, rgb(0xFF8A80), fade);
    } else {
        font_.draw(s, x2 + 40, top + 78, formatCode(settings_.code), 64, rgb(th.text), fade);
        uint32_t dot = 0xFFC107;
        if (st.relayState == RelayState::Waiting) dot = 0x4CD98A;
        if (st.relayState == RelayState::Error) dot = 0xFF5A5A;
        double pulse = settings_.animations ? 0.6 + 0.4 * std::sin(t * 4) : 1;
        circle(s, float(x2 + 52), float(top + 192), 9, rgb(dot), int(fade * pulse));
        std::string msg = st.relayMessage.empty() ? "Verbinde…" : st.relayMessage;
        while (msg.size() > 4 && font_.measure(msg, 26) > cardW - 110) msg = msg.substr(0, msg.size() - 4) + "…";
        font_.draw(s, x2 + 72, top + 176, msg, 26, rgb(th.textDim), fade);
    }

    drawHintBar(s, {{"OPTIONS", "Menü & Einstellungen"}, {"PS", "App verlassen"}}, 960);
    font_.drawCentered(s, cx, 1030, "Made by tec-ali", 22, rgb(th.textDim), fade * 3 / 4);
}

void Ui::drawMirror(const Surface& s, double t, const ServerStatus& st, const Frame* frame) {
    if (menuOpen_ || keyboardOpen_) {
        // Standbild (abgedunkelt) zwischenspeichern, damit das Menue fluessig bleibt.
        size_t n = size_t(s.pitch) * s.height;
        bool refresh = backdrop_.size() != n || backdropSeq_ == ~0ull || backdropTheme_ != settings_.theme ||
                       (frame->seq != backdropSeq_ && int(t * 5) != int((t - 0.0167) * 5));
        if (refresh) {
            drawFrame(s, *frame, settings_.displayMode);
            darken(s, 130);
            backdrop_.assign(s.pixels, s.pixels + n);
            backdropSeq_ = frame->seq;
            backdropTheme_ = settings_.theme;
        } else {
            std::copy(backdrop_.begin(), backdrop_.end(), s.pixels);
        }
        return;
    }
    drawFrame(s, *frame, settings_.displayMode);
    double since = t - connectTime_;
    if (settings_.animations && since < 0.5) darken(s, int(255 * (1 - easeOut(since / 0.5))));
    if (settings_.showStats) drawStats(s, st, frame, t);
}

void Ui::drawStats(const Surface& s, const ServerStatus& st, const Frame* frame, double) {
    const Theme& th = theme();
    char line[160];
    snprintf(line, sizeof(line), "%.0f FPS  ·  %dx%d  ·  %.1f Mbit/s  ·  %s", fps_, frame->width, frame->height,
             mbps_, st.clientIsRemote ? "Fern" : "WLAN");
    int w = font_.measure(line, 26) + 48;
    roundRect(s, s.width - w - 30, 30, w, 52, 26, rgb(0x000000), 150);
    circle(s, float(s.width - w - 6), 56.0f, 7, rgb(th.accent), 255);
    font_.draw(s, s.width - w + 4, 40, line, 26, rgb(0xFFFFFF));
}

void Ui::drawToast(const Surface& s, double t) {
    double age = t - toastStart_;
    if (age < 0 || age > 3.5 || toastMsg_.empty()) return;
    const Theme& th = theme();
    double in = settings_.animations ? easeOut(age / 0.35) : 1;
    double out = age > 3.0 ? 1 - (age - 3.0) / 0.5 : 1;
    int alpha = int(255 * std::min(in, out));
    int w = font_.measure(toastMsg_, 32) + 110;
    int y = int(-80 + 120 * in);
    int x = (s.width - w) / 2;
    roundRect(s, x, y, w, 70, 35, rgb(th.card), alpha * 235 / 255);
    roundRectOutline(s, x, y, w, 70, 35, 2, rgb(th.accent), alpha / 2);
    circle(s, float(x + 40), float(y + 35), 10, rgb(th.accent), alpha);
    font_.draw(s, x + 66, y + 16, toastMsg_, 32, rgb(th.text), alpha);
}

void Ui::drawButtonGlyph(const Surface& s, int cx, int cy, const std::string& which) {
    const Theme& th = theme();
    uint32_t fg = rgb(th.text);
    if (which == "X" || which == "O" || which == "□" || which == "△") {
        ring(s, float(cx), float(cy), 17, 3, fg, 200);
        font_.drawCentered(s, cx, cy - 16, which, 26, fg);
        return;
    }
    int w = font_.measure(which, 20) + 28;
    roundRectOutline(s, cx - w / 2, cy - 18, w, 36, 18, 3, fg, 200);
    font_.drawCentered(s, cx, cy - 12, which, 20, fg);
}

void Ui::drawHintBar(const Surface& s, const std::vector<std::pair<std::string, std::string>>& hints, int y) {
    const Theme& th = theme();
    int total = 0;
    std::vector<int> widths;
    for (auto& h : hints) {
        int gw = (h.first.size() <= 3) ? 40 : font_.measure(h.first, 20) + 28;
        int w = gw + 14 + font_.measure(h.second, 28);
        widths.push_back(w);
        total += w;
    }
    total += int(hints.size() - 1) * 60;
    int x = (s.width - total) / 2;
    for (size_t i = 0; i < hints.size(); i++) {
        int gw = (hints[i].first.size() <= 3) ? 40 : font_.measure(hints[i].first, 20) + 28;
        drawButtonGlyph(s, x + gw / 2, y + 18, hints[i].first);
        font_.draw(s, x + gw + 14, y, hints[i].second, 28, rgb(th.textDim));
        x += widths[i] + 60;
    }
}

void Ui::drawMenu(const Surface& s, double t) {
    const Theme& th = theme();
    const double appear = settings_.animations ? easeOut((t - menuAnimStart_) / 0.3) : 1;
    const int panelW = 760;
    const int x = s.width - int(panelW * appear) - 40 + int((1 - appear) * 40);
    const int y = 40, h = s.height - 80;
    const int alpha = int(255 * appear);

    roundRect(s, x, y, panelW, h, 36, rgb(th.card), th.cardAlpha * alpha / 255);
    roundRectOutline(s, x, y, panelW, h, 36, 2, rgb(th.accent), 60 * alpha / 255);
    font_.draw(s, x + 50, y + 40, "Einstellungen", 56, rgb(th.text), alpha);
    {
        const char* credit = "by tec-ali";
        font_.draw(s, x + panelW - 56 - font_.measure(credit, 24), y + 66, credit, 24, rgb(th.accent), alpha);
    }

    auto items = visibleItems();
    const int itemH = 74, listTop = y + 136;
    float target = float(listTop + menuIndex_ * itemH);
    // Zeitbasiert, damit die Markierung gleich schnell ist – egal wie viele Bilder pro Sekunde.
    const double dt = std::max(0.0, std::min(0.1, t - lastMenuDraw_));
    lastMenuDraw_ = t;
    const float k = float(1.0 - std::exp(-dt * 22.0));
    highlightY_ = settings_.animations ? highlightY_ + (target - highlightY_) * k : target;
    if (std::fabs(highlightY_ - target) > 400 || std::fabs(highlightY_ - target) < 0.5f) highlightY_ = target;
    highlightMoving_ = highlightY_ != target;
    roundRect(s, x + 26, int(highlightY_), panelW - 52, itemH - 10, 22, rgb(th.accent), 60 * alpha / 255);
    roundRectOutline(s, x + 26, int(highlightY_), panelW - 52, itemH - 10, 22, 2, rgb(th.accent), alpha);

    for (size_t i = 0; i < items.size(); i++) {
        const int iy = listTop + int(i) * itemH;
        const bool sel = int(i) == menuIndex_;
        font_.draw(s, x + 56, iy + 15, itemLabel(items[i]), 32, rgb(sel ? th.text : th.textDim), alpha);
        std::string value = itemValue(items[i]);
        if (value.empty()) continue;
        const bool cyclic = items[i] != Item::RelayServer && items[i] != Item::NewCode;
        int vw = font_.measure(value, 30);
        int vx = x + panelW - 70 - vw;
        uint32_t vc = rgb(sel ? th.accent : th.textDim);
        if (cyclic && sel) {
            font_.draw(s, vx - 36, iy + 15, "‹", 32, vc, alpha);
            font_.draw(s, x + panelW - 60, iy + 15, "›", 32, vc, alpha);
        }
        font_.draw(s, vx, iy + 17, value, 30, vc, alpha);
    }

    // Erklaerung zum gewaehlten Punkt
    const char* help = "";
    switch (items[std::min(menuIndex_, int(items.size()) - 1)]) {
        case Item::Theme: help = "Farben und Stimmung der Oberfläche"; break;
        case Item::DisplayMode: help = "Einpassen: alles sichtbar · Ausfüllen: ohne Rand · Strecken"; break;
        case Item::StreamRes: help = "Wird an das Handy geschickt. Weniger = flüssiger"; break;
        case Item::Stats: help = "Zeigt Bilder pro Sekunde und Datenrate"; break;
        case Item::Animations: help = "Bewegte Hintergründe und Übergänge"; break;
        case Item::Remote: help = "Verbinden aus jedem Netz über einen Relay-Server"; break;
        case Item::RelayServer: help = "Adresse deines Relay-Servers (X zum Bearbeiten)"; break;
        case Item::NewCode: help = "Alte Kopplungen werden damit ungültig"; break;
        case Item::Close: help = ""; break;
    }
    fillRect(s, x + 50, y + h - 170, panelW - 100, 1, mix(rgb(th.card), rgb(th.textDim), 90));
    font_.draw(s, x + 56, y + h - 150, help, 24, rgb(th.textDim), alpha);

    // Tastenhinweise
    int hx = x + 56, hy = y + h - 90;
    drawButtonGlyph(s, hx + 20, hy + 18, "X");
    hx += 50 + font_.draw(s, hx + 50, hy + 2, "Wählen", 26, rgb(th.textDim), alpha) + 40;
    drawButtonGlyph(s, hx + 34, hy + 18, "←→");
    hx += 76 + font_.draw(s, hx + 76, hy + 2, "Ändern", 26, rgb(th.textDim), alpha) + 40;
    drawButtonGlyph(s, hx + 20, hy + 18, "O");
    font_.draw(s, hx + 50, hy + 2, "Zurück", 26, rgb(th.textDim), alpha);
}

void Ui::drawKeyboard(const Surface& s, double t) {
    const Theme& th = theme();
    darken(s, 110);
    const int w = 1180, h = 700;
    const int x = (s.width - w) / 2, y = (s.height - h) / 2;
    roundRect(s, x, y, w, h, 36, rgb(th.card), 245);
    roundRectOutline(s, x, y, w, h, 36, 2, rgb(th.accent), 120);
    font_.draw(s, x + 50, y + 36, "Relay-Server eingeben", 44, rgb(th.text));
    font_.draw(s, x + 50, y + 94, "z. B. meinserver.de  oder  203.0.113.7:9989", 26, rgb(th.textDim));

    // Eingabefeld mit blinkendem Cursor
    roundRect(s, x + 50, y + 144, w - 100, 80, 20, rgb(th.bgTop), 255);
    roundRectOutline(s, x + 50, y + 144, w - 100, 80, 20, 2, rgb(th.accent), 200);
    int tw = font_.draw(s, x + 76, y + 162, keyboardText_, 38, rgb(th.text));
    if (std::fmod(t, 1.0) < 0.55 || !settings_.animations) fillRect(s, x + 80 + tw, y + 160, 3, 48, rgb(th.accent));

    const int keyW = 98, keyH = 72, gap = 10;
    for (int r = 0; r < kKeyboardTextRows; r++) {
        const char* row = kKeyboardRows[r];
        int n = int(strlen(row));
        int rx = x + (w - (n * keyW + (n - 1) * gap)) / 2;
        int ry = y + 250 + r * (keyH + gap);
        for (int c = 0; c < n; c++) {
            bool sel = r == kbRow_ && c == kbCol_;
            int kx = rx + c * (keyW + gap);
            roundRect(s, kx, ry, keyW, keyH, 16, rgb(sel ? th.accent : th.bgBottom), sel ? 255 : 200);
            char ch[2] = {row[c], 0};
            font_.drawCentered(s, kx + keyW / 2, ry + 14, ch, 36, rgb(sel ? 0xFFFFFF : th.text));
        }
    }
    int ay = y + 250 + kKeyboardTextRows * (keyH + gap);
    const int aw = 300;
    int ax = x + (w - (3 * aw + 2 * gap)) / 2;
    for (int c = 0; c < 3; c++) {
        bool sel = kbRow_ == kKeyboardTextRows && kbCol_ == c;
        roundRect(s, ax + c * (aw + gap), ay, aw, keyH, 16, rgb(sel ? th.accent : th.bgBottom), sel ? 255 : 200);
        font_.drawCentered(s, ax + c * (aw + gap) + aw / 2, ay + 16, kKeyboardActions[c], 32,
                           rgb(sel ? 0xFFFFFF : th.text));
    }
    font_.drawCentered(s, s.width / 2, y + h - 52, "X Taste   ·   □ Löschen   ·   OPTIONS Fertig   ·   O Abbrechen", 24,
                       rgb(th.textDim));
}

}  // namespace psshare
