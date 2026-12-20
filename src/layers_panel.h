// Layers panel along the right edge: every Tileset and TileMap by name, front to back.
#pragma once
#include <SDL.h>
#include <vector>
#include "config.h"
#include "tileset.h"

struct LayersPanel {
    static constexpr int W = 200;                          // screen pixels
    static constexpr int PAD = 8;
    static constexpr int ROW_H = 7 * FONT_SCALE + 2 * PAD;  // one layer per row
    static constexpr int HEADER_H = ROW_H;                  // "LAYERS" title above the list
    static constexpr int CHIP = 7 * FONT_SCALE;             // kind color square before the name

    int scroll = 0;  // rows scrolled off the top

    static bool contains(int sx, int sw) { return sx >= sw - W && sx < sw; }

    // Index into `sets` of the layer row under screen point (sx, sy), or -1.
    // Rows list the windows front to back: the first row is the last (topmost) window.
    int layerAt(int sx, int sy, int sw, int sh, int count) const;

    // Scroll by `rows` (positive: down), kept within the list.
    void scrollBy(int rows, int sh, int count);

    // `hover` is the layer under the mouse and `selected` the current selection, -1 if none.
    void draw(SDL_Renderer* r, int sw, int sh, const std::vector<Tileset>& sets,
              int hover, int selected);

private:
    static int visibleRows(int sh) { return SDL_max(0, (sh - HEADER_H) / ROW_H); }
    void clampScroll(int sh, int count);
};
