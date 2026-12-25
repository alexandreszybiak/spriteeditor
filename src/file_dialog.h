// The system's "Open", "Save As" and "Select Folder" dialogs.
#pragma once
#include <SDL.h>
#include <string>

// Ask where to save the project, starting from `current` (a UTF-8 path: its folder, if it
// exists, and its file name; may be empty). Blocks until answered; asks before choosing an existing file.
// Returns the UTF-8 path chosen, empty if canceled. `failed` tells an error (logged) from that.
std::string askSavePath(SDL_Window* owner, const std::string& current, bool& failed);

// The same, asking which existing project to open; starts in the folder of `current`.
std::string askOpenPath(SDL_Window* owner, const std::string& current, bool& failed);

// The same, asking for a folder to export to; starts in the folder `current`, if it exists.
std::string askExportFolder(SDL_Window* owner, const std::string& current, bool& failed);
