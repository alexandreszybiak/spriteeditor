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
// Layout of a window whose canvas covers world rect (wx, wy, ww, wh).
TilesetLayout layoutOf(const Camera& cam, int wx, int wy, int ww, int wh);

// Edges of a window being resized (bits of Hit::edges).
enum Edge { EDGE_LEFT = 1, EDGE_RIGHT = 2, EDGE_BOTTOM = 4, EDGE_TOP = 8 };
constexpr int RESIZE_GRAB   = 4;   // screen px outside the frame that still grab its edge
constexpr int RESIZE_CORNER = 14;  // screen px from a corner that grab both its edges

enum class Part { None, Title, Body, Border };
// `edges`: on the border of a resizable window (Tileset or TileMap), the top edge of its title
// bar, or just outside the frame, the edges a drag from there resizes; 0 elsewhere (the rest of
// the title bar moves the window instead).
struct Hit { int index = -1; Part part = Part::None; int edges = 0; };

// Whether window `t` can be resized by dragging its frame.
inline bool resizable(const Tileset& t) { return t.paintable() || t.isMap(); }

// Topmost tileset window under screen point (sx, sy), and which part of it was hit.
Hit hitTest(const std::vector<Tileset>& sets, const Camera& cam, int sx, int sy);

// Button bar shown under the frame of the selected AnimationViewer `t` (laid out as `l`), in the
// frame's color: its buttons in a row from the left, then the frame counter ("2 / 5"). At least
// as wide as the frame.
namespace ViewerBar {
    constexpr int BTN = 20;  // button size in screen px
    constexpr int PAD = 2;   // around and between buttons
    enum { PREV, PLAY, STOP, NEXT, ADD, COUNT };  // buttons, left to right
    SDL_Rect bar(const TilesetLayout& l, const Tileset& t);
    SDL_Rect button(const TilesetLayout& l, int i);
    // Index of the button under screen point (sx, sy), -1 if none.
    int buttonAt(const TilesetLayout& l, int sx, int sy);
    void draw(SDL_Renderer* r, const TilesetLayout& l, const Tileset& t, int hover);
}

// Draw a window. For a TileMap, `source` is the tileset it uses (nullptr if it no longer exists).
// Without `chrome`, only its pixels are drawn: no frame, title, shadow or tile grid.
// `above` holds the screen frames of the `aboveCount` windows drawn on top of it: the parts of
// its frame under them are drawn grey.
void drawTileset(SDL_Renderer* r, const Camera& cam, const Tileset& t, const Tileset* source,
                 int sw, int sh, bool active, bool chrome, const SDL_Rect* above, int aboveCount);
