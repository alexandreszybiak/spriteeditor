// Tool properties (the property bar's options) and the last project file, kept between
// runs in the user's AppData folder.
#pragma once
#include <string>
#include "toolbox.h"

struct ToolSettings {
    bool fillContiguous = true;                // Fill: only the connected area
    FillScope fillScope = FillScope::TileSet;  // Fill: what it may reach
    bool moveSnap = true;                      // Select / Move: move windows by whole tiles
    std::string project;                       // last project file opened or saved (UTF-8), empty: the default
};

// Read the settings from %APPDATA%\SpriteEditor\settings.ini. Missing or unreadable values
// keep their defaults.
ToolSettings loadToolSettings();

// Write the settings there, creating the folder if needed. False (and logged) on error.
bool saveToolSettings(const ToolSettings& s);
