#include "settings.h"
#include <cstdio>
#include <cstring>
#include <string>

// The file is plain text, one "key=value" per line:
//   fill_contiguous=1
//   fill_scope=tileset      (tile, tileset or all)
//   move_snap=1
//   project=C:\Art\hero.sprs   (UTF-8; left out for the default project)
// Unknown keys and bad values are ignored, so older and newer versions can share it.

static const char* const SCOPE_KEYS[PropertyBar::SCOPE_COUNT] = {"tile", "tileset", "all"};

// %APPDATA%\SpriteEditor\settings.ini (SDL creates the folder); empty if SDL cannot tell.
static std::string settingsPath() {
    char* dir = SDL_GetPrefPath("", "SpriteEditor");
    if (!dir) {
        std::fprintf(stderr, "No settings folder: %s\n", SDL_GetError());
        return {};
    }
    std::string path = std::string(dir) + "settings.ini";
    SDL_free(dir);
    return path;
}

ToolSettings loadToolSettings() {
    ToolSettings s;
    std::string path = settingsPath();
    if (path.empty()) return s;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return s;  // first run: no file yet
    char line[4096];
    while (std::fgets(line, sizeof line, f)) {
        line[std::strcspn(line, "\r\n")] = '\0';
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const std::string key = line, value = eq + 1;
        if (key == "fill_contiguous" && (value == "0" || value == "1")) {
            s.fillContiguous = value == "1";
        } else if (key == "move_snap" && (value == "0" || value == "1")) {
            s.moveSnap = value == "1";
        } else if (key == "project") {
            s.project = value;
        } else if (key == "fill_scope") {
            for (int i = 0; i < PropertyBar::SCOPE_COUNT; ++i)
                if (value == SCOPE_KEYS[i]) s.fillScope = (FillScope)i;
        }
    }
    std::fclose(f);
    return s;
}

bool saveToolSettings(const ToolSettings& s) {
    std::string path = settingsPath();
    if (path.empty()) return false;
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) {
        std::fprintf(stderr, "Cannot write %s\n", path.c_str());
        return false;
    }
    std::fprintf(f, "fill_contiguous=%d\nfill_scope=%s\nmove_snap=%d\n", s.fillContiguous ? 1 : 0,
                 SCOPE_KEYS[(int)s.fillScope], s.moveSnap ? 1 : 0);
    if (!s.project.empty()) std::fprintf(f, "project=%s\n", s.project.c_str());
    bool ok = std::fclose(f) == 0;
    if (!ok) std::fprintf(stderr, "Cannot write %s\n", path.c_str());
    return ok;
}
