// Tool properties (the property bar's options), the last project file and the recent ones, kept
// between runs in the user's AppData folder.
#pragma once
#include <string>
#include <vector>
#include "toolbox.h"

struct ToolSettings {
    bool fillContiguous = true;                // Fill: only the connected area
    FillScope fillScope = FillScope::TileSet;  // Fill: what it may reach
    bool moveSnap = true;                      // Select / Move: move windows by whole tiles
    std::string project;                       // last project file opened or saved (UTF-8), empty: the default
    static constexpr int MAX_RECENT = 8;
    std::vector<std::string> recent;           // project files opened or saved (UTF-8), latest first

    // Put `path` first in `recent`, dropping its older entry and those past MAX_RECENT.
    void addRecent(const std::string& path);
    // Take `path` out of `recent`.
    void removeRecent(const std::string& path);
};

// Read the settings from %APPDATA%\SpriteEditor\settings.ini. Missing or unreadable values
// keep their defaults.
ToolSettings loadToolSettings();

// Write the settings there, creating the folder if needed. False (and logged) on error.
bool saveToolSettings(const ToolSettings& s);
