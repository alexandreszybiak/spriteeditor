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

// Button bar shown under the frame of the selected AnimationViewer, in the frame's color.
// At least as wide as the frame; its buttons sit in a row from the left.
namespace ViewerBar {
    constexpr int BTN = 20;  // button size in screen px
    constexpr int PAD = 2;   // around and between buttons
    constexpr int COUNT = 1; // buttons: + (does nothing yet)
    SDL_Rect bar(const TilesetLayout& l);
    SDL_Rect button(const TilesetLayout& l, int i);
    // Index of the button under screen point (sx, sy), -1 if none.
    int buttonAt(const TilesetLayout& l, int sx, int sy);
    void draw(SDL_Renderer* r, const TilesetLayout& l, int hover);
}

// Draw a window. For a TileMap, `source` is the tileset it uses (nullptr if it no longer exists).
// Without `chrome`, only its pixels are drawn: no frame, title, shadow or tile grid.
void drawTileset(SDL_Renderer* r, const Camera& cam, const Tileset& t, const Tileset* source,
                 int sw, int sh, bool active, bool chrome);
