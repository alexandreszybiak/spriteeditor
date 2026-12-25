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
//   export=C:\Art\hero.sprs|C:\Game\img    (UTF-8; a project and its export folder, one line each)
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

static bool samePath(const std::string& a, const std::string& b) {
    return SDL_strcasecmp(a.c_str(), b.c_str()) == 0;  // Windows ignores case
}

std::string ToolSettings::exportFolder(const std::string& path) const {
    const std::string p = preferredPath(path);
    for (const auto& e : exports)
        if (samePath(e.first, p)) return e.second;
    return {};
}

void ToolSettings::setExportFolder(const std::string& path, const std::string& folder) {
    const std::string p = preferredPath(path);
    exports.erase(std::remove_if(exports.begin(), exports.end(), [&](const auto& e) {
        return samePath(e.first, p);
    }), exports.end());
    if (folder.empty()) return;
    exports.insert(exports.begin(), {p, folder});
    if (exports.size() > MAX_EXPORTS) exports.resize(MAX_EXPORTS);
}

void ToolSettings::removeRecent(const std::string& path) {
    const std::string p = preferredPath(path);
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const std::string& other) {
        return samePath(other, p);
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
        } else if (key == "export") {
            const size_t bar = value.find('|');  // which no Windows path can have
            if (bar != std::string::npos && bar > 0 && bar + 1 < value.size() &&
                s.exports.size() < ToolSettings::MAX_EXPORTS)
                s.exports.push_back({value.substr(0, bar), value.substr(bar + 1)});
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
    for (const auto& e : s.exports) std::fprintf(f, "export=%s|%s\n", e.first.c_str(), e.second.c_str());
    bool ok = std::fclose(f) == 0;
    if (!ok) std::fprintf(stderr, "Cannot write %s\n", path.c_str());
    return ok;
}
