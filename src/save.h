// Saving every tileset and tilemap to a file, and loading them back.
#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include "tileset.h"

// The save file: saves/project.sprs in the folder the exe is in. Each save overwrites it.
std::string savePath();

// Write every window, back to front: kind, id, name, position, size, tile size, and a
// tileset's pixels or a tilemap's tileset and cells. Written to a temporary file first, then
// moved over `path`, so a failed save leaves the previous one intact. False (and logged) on error.
bool saveProject(const std::string& path, const std::vector<Tileset>& sets);

// Replace `sets` with the windows saved in `path`, creating the tilesets' textures. False if
// there is no such file (sets left empty), or if it is unreadable or invalid (logged; sets
// left empty). `nextTilesetId` / `nextTileMapId` become one past the highest id of each kind.
bool loadProject(SDL_Renderer* r, const std::string& path, std::vector<Tileset>& sets,
                 int& nextTilesetId, int& nextTileMapId);
