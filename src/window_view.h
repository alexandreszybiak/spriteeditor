// Tileset/TileMap windows on screen: layout, hit testing and drawing.
#pragma once
#include <SDL.h>
#include <vector>
#include "camera.h"
#include "tileset.h"

// Screen rect covering world rect (wx, wy, ww, wh); edges rounded so adjacent rects meet exactly.
SDL_Rect worldRect(const Camera& cam, int wx, int wy, int ww, int wh);

// Screen-space parts of a tileset window.
struct TilesetLayout {
    SDL_Rect body;   // the pixel canvas
    SDL_Rect frame;  // whole window, including title bar and borders
    SDL_Rect title;  // drag handle
};

TilesetLayout layoutOf(const Camera& cam, const Tileset& t);

enum class Part { None, Title, Body, Border };
struct Hit { int index = -1; Part part = Part::None; };

// Topmost tileset window under screen point (sx, sy), and which part of it was hit.
Hit hitTest(const std::vector<Tileset>& sets, const Camera& cam, int sx, int sy);

// Draw a window. For a TileMap, `source` is the tileset it uses (nullptr if it no longer exists).
// Without `chrome`, only its pixels are drawn: no frame, title, shadow or tile grid.
void drawTileset(SDL_Renderer* r, const Camera& cam, const Tileset& t, const Tileset* source,
                 int sw, int sh, bool active, bool chrome);
