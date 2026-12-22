// Saving every window (tileset, tilemap, animation viewer) to a file, and loading them back.
#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include "tileset.h"

// The default project file: saves/project.sprs in the folder the exe is in. Loaded at startup when
// no other project is remembered, and what Save As suggests for a new project.
std::string savePath();

// The view: the world point at the center of the screen, and the zoom level. Saved as the
// center, not the top-left corner, so the same spot stays centered at another window size.
struct SavedView {
    float centerX = 0, centerY = 0;
    int zoom = 0;  // 0: none (saves made before the view was saved)
};

// Write the view, then every window, back to front: kind, id, name, position, size, tile size,
// and a tileset's pixels, a tilemap's tileset and cells, or an animation viewer's tileset and frames. Written to a temporary file first,
// then moved over `path`, so a failed save leaves the previous one intact. False (and logged)
// on error.
bool saveProject(const std::string& path, const std::vector<Tileset>& sets, const SavedView& view);

// The windows as they would be saved, without the view: equal snapshots mean nothing a save
// keeps has changed (moving the camera does not count).
std::vector<unsigned char> projectSnapshot(const std::vector<Tileset>& sets);

// Replace `sets` with the windows saved in `path`, creating the tilesets' textures, and set
// `view` to the saved view (zoom 0 if the file has none). False if there is no such file (sets
// left empty), or if it is unreadable or invalid (logged; sets left empty). `nextTilesetId`,
// `nextTileMapId` and `nextViewerId` become one past the highest id of each kind.
bool loadProject(SDL_Renderer* r, const std::string& path, std::vector<Tileset>& sets,
                 SavedView& view, int& nextTilesetId, int& nextTileMapId, int& nextViewerId);
