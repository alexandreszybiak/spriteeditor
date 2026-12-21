// Layers panel along the right edge: every Tileset, TileMap and AnimationViewer by name, front to
// back.
#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include "config.h"
#include "tileset.h"

struct LayersPanel {
    static constexpr int W = 200;                          // screen pixels
    static constexpr int PAD = 8;
    static constexpr int ROW_H = 7 * FONT_SCALE + 2 * PAD;  // one layer per row
    static constexpr int HEADER_H = ROW_H;                  // "LAYERS" title above the list
    static constexpr int CHIP = 7 * FONT_SCALE;             // kind color square before the name

    // Longest name that fits in a row, after the kind chip.
    static constexpr int NAME_MAX = (W - 3 * PAD - CHIP + FONT_SCALE) / (6 * FONT_SCALE);

    int scroll = 0;  // rows scrolled off the top

    // Renaming (F2): the layer's row becomes a text field. Keyboard input belongs to it until
    // Enter saves or Esc cancels; a click anywhere saves.
    WindowRef renaming;    // the layer being renamed, none if not renaming
    std::string editText;  // the name being typed

    // Start renaming layer `index` of `sets`, scrolling its row into view.
    void beginRename(const std::vector<Tileset>& sets, int index, int sh);
    // Stop renaming; with `keep`, a non-empty name replaces the layer's name.
    void endRename(std::vector<Tileset>& sets, bool keep);
    void onText(const char* s);  // typed characters (SDL_TEXTINPUT)
    void onBackspace();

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
