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
    static constexpr int ROW_H = TEXT_H + 2 * PAD;  // one layer per row
    static constexpr int HEADER_H = ROW_H;          // "LAYERS" title above the list
    static constexpr int TOP = MENU_BAR_H;          // the panel starts under the menu bar
    static constexpr int LIST_Y = TOP + HEADER_H;   // first row
    static constexpr int CHIP = TEXT_H;             // kind color square before the name

    static constexpr int OVERLAY = 14;              // overlay color swatch at the end of the row

    // Widest name (screen px) that fits in a row between the kind chip and the overlay swatch,
    // with room for the caret.
    static constexpr int NAME_W = W - 4 * PAD - CHIP - OVERLAY - 4;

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

    // Reordering: pressing a row and dragging it past DRAG_THRESHOLD moves that layer to the gap
    // between rows nearest the mouse when the button is released.
    int pressed = -1;        // index of the layer whose row the left button went down on, or -1
    int pressY = 0;          // screen y of that press
    bool reordering = false; // the press has become a drag

    void press(int index, int sy) { pressed = index; pressY = sy; reordering = false; }
    void cancelPress() { pressed = -1; reordering = false; }
    // Mouse moved to screen y `sy` with the button down: starts the drag past the threshold.
    void dragTo(int sy);
    // Button released at screen y `sy`: moves the dragged layer, if any, and ends the press.
    // True if the layer order changed.
    bool release(std::vector<Tileset>& sets, int sy);

    static bool contains(int sx, int sw) { return sx >= sw - W && sx < sw; }

    // Index into `sets` of the layer row under screen point (sx, sy), or -1.
    // Rows list the windows front to back: the first row is the last (topmost) window.
    int layerAt(int sx, int sy, int sw, int sh, int count) const;

    // Overlay swatch in the row whose top is at screen y `rowY`; a click on it (or right around
    // it, see overOverlay) opens the palette.
    static SDL_Rect overlaySwatch(int rowY, int sw) {
        return SDL_Rect{sw - PAD - OVERLAY, rowY + (ROW_H - OVERLAY) / 2, OVERLAY, OVERLAY};
    }
    static bool overOverlay(int sx, int sw) { return sx >= sw - OVERLAY - PAD - PAD / 2 && sx < sw; }

    // Delete button at the right end of the header: it deletes the current selection.
    static SDL_Rect deleteButton(int sw) {
        return SDL_Rect{sw - PAD / 2 - (HEADER_H - 4), TOP + 2, HEADER_H - 4, HEADER_H - 5};
    }
    static bool overDelete(int sx, int sy, int sw) {
        SDL_Point p{sx, sy};
        SDL_Rect b = deleteButton(sw);
        return SDL_PointInRect(&p, &b);
    }

    // Scroll by `rows` (positive: down), kept within the list.
    void scrollBy(int rows, int sh, int count);

    // `hover` is the layer under the mouse and `selected` the current selection, -1 if none;
    // `my` is the mouse's screen y, for the drop marker while reordering.
    // `deleteHover`: the mouse is over the delete button; `overlayHover`: over the overlay swatch
    // of layer `hover`.
    void draw(SDL_Renderer* r, int sw, int sh, const std::vector<Tileset>& sets,
              int hover, int selected, int my, bool deleteHover, bool overlayHover);

private:
    static int visibleRows(int sh) { return SDL_max(0, (sh - LIST_Y) / ROW_H); }
    // The gap between rows nearest screen y `sy`, as the row it comes before (0: above the
    // first row, count: below the last).
    int gapAt(int sy, int count) const;
    void clampScroll(int sh, int count);
};
