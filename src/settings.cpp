#include "settings.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

// The file is plain text, one "key=value" per line:
//   fill_contiguous=1
//   fill_scope=tileset      (tile, tileset or all)
//   move_snap=1
//   recent=C:\Art\hero.sprs    (UTF-8; one line per recent project, latest first)
//   project=...                (from older versions, the last project: read as a recent one)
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

// `path` with one kind of separator, so a file is always written the same way.
static std::string preferredPath(const std::string& path) {
    return std::filesystem::u8path(path).make_preferred().u8string();
}

void ToolSettings::removeRecent(const std::string& path) {
    const std::string p = preferredPath(path);
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const std::string& other) {
        return SDL_strcasecmp(other.c_str(), p.c_str()) == 0;  // Windows ignores case
    }), recent.end());
}

void ToolSettings::addRecent(const std::string& path) {
    const std::string p = preferredPath(path);  // a copy: `path` may be an entry of `recent`
    removeRecent(p);
    recent.insert(recent.begin(), p);
    if (recent.size() > MAX_RECENT) recent.resize(MAX_RECENT);
}

ToolSettings loadToolSettings() {
    ToolSettings s;
    std::string path = settingsPath();
    if (path.empty()) return s;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return s;  // first run: no file yet
    std::string lastProject;  // the "project" key of older versions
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
            lastProject = value;
        } else if (key == "recent") {
            if (!value.empty() && s.recent.size() < ToolSettings::MAX_RECENT) s.recent.push_back(value);
        } else if (key == "fill_scope") {
            for (int i = 0; i < PropertyBar::SCOPE_COUNT; ++i)
                if (value == SCOPE_KEYS[i]) s.fillScope = (FillScope)i;
        }
    }
    std::fclose(f);
    if (!lastProject.empty()) s.addRecent(lastProject);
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
    for (const std::string& path : s.recent) std::fprintf(f, "recent=%s\n", path.c_str());
    bool ok = std::fclose(f) == 0;
    if (!ok) std::fprintf(stderr, "Cannot write %s\n", path.c_str());
    return ok;
}
