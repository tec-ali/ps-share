#include "settings.h"

#include <sys/stat.h>
#include <sys/types.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

namespace psshare {

namespace {

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

void makeParentDirs(const std::string& path) {
    for (size_t i = 1; i < path.size(); i++) {
        if (path[i] == '/') mkdir(path.substr(0, i).c_str(), 0777);
    }
}

}  // namespace

const StreamResolution* streamResolutions(int* count) {
    static const StreamResolution list[] = {
        {"Automatisch", 0, 0},
        {"540p (schnell)", 960, 540},
        {"720p (HD)", 1280, 720},
        {"1080p (Full HD)", 1920, 1080},
    };
    if (count) *count = int(sizeof(list) / sizeof(list[0]));
    return list;
}

bool Settings::load(const std::string& path) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return false;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        std::string l(line);
        size_t eq = l.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(l.substr(0, eq));
        std::string val = trim(l.substr(eq + 1));
        int n = atoi(val.c_str());
        if (key == "theme") theme = n;
        else if (key == "display_mode") displayMode = DisplayMode(n >= 0 && n <= 2 ? n : 0);
        else if (key == "stream_res") streamRes = n;
        else if (key == "show_stats") showStats = n != 0;
        else if (key == "animations") animations = n != 0;
        else if (key == "relay_enabled") relayEnabled = n != 0;
        else if (key == "relay_host") relayHost = val;
        else if (key == "relay_port") relayPort = (n > 0 && n < 65536) ? n : 9989;
        else if (key == "code") code = val;
    }
    fclose(f);
    int resCount = 0;
    streamResolutions(&resCount);
    if (streamRes < 0 || streamRes >= resCount) streamRes = 0;
    return true;
}

bool Settings::save(const std::string& path) const {
    makeParentDirs(path);
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return false;
    fprintf(f, "theme=%d\n", theme);
    fprintf(f, "display_mode=%d\n", int(displayMode));
    fprintf(f, "stream_res=%d\n", streamRes);
    fprintf(f, "show_stats=%d\n", showStats ? 1 : 0);
    fprintf(f, "animations=%d\n", animations ? 1 : 0);
    fprintf(f, "relay_enabled=%d\n", relayEnabled ? 1 : 0);
    fprintf(f, "relay_host=%s\n", relayHost.c_str());
    fprintf(f, "relay_port=%d\n", relayPort);
    fprintf(f, "code=%s\n", code.c_str());
    fclose(f);
    return true;
}

void Settings::ensureCode() {
    if (code.size() != 6) newCode();
}

void Settings::newCode() {
    std::mt19937 rng(uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) ^
                     uint32_t(std::chrono::system_clock::now().time_since_epoch().count()));
    char buf[8];
    snprintf(buf, sizeof(buf), "%06u", unsigned(rng() % 1000000u));
    code = buf;
}

}  // namespace psshare
