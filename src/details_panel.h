// Layer details panel along the bottom edge, between the toolbox and the layers panel: what the
// current selection is (kind, name, size, position, the tileset it uses). For an
// AnimationViewer, also its playback buttons and its frames as a row of thumbnails, each with
// the tile index it shows under it, which can be typed in.
#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include "config.h"
#include "layers_panel.h"
#include "tileset.h"
#include "toolbox.h"

struct DetailsPanel {
    static constexpr int PAD = 8;                     // screen pixels
    static constexpr int HEADER_H = TEXT_H + 2 * PAD;  // kind, name and summary
    static constexpr int BTN = 20, BTN_GAP = 2;       // viewer buttons
    static constexpr int BAR_H = BTN + 2 * 4;         // row of viewer buttons
    static constexpr int THUMB = 48, THUMB_GAP = 6;   // frame thumbnails
    static constexpr int LABEL_H = TEXT_H + 8;        // tile index under each thumbnail
    static constexpr int H = HEADER_H + BAR_H + THUMB + LABEL_H + PAD;
    static constexpr int LINE_H = TEXT_H + 8;         // detail lines of other windows
    static constexpr int MAX_DIGITS = 5;              // a tileset has at most 65536 tiles

    // Viewer buttons, left to right: previous frame, play, stop, next frame, add a frame.
    enum { PREV, PLAY, STOP, NEXT, ADD, BUTTON_COUNT };

    // The panel on a screen sw x sh.
    static SDL_Rect area(int sw, int sh) {
        return SDL_Rect{Toolbox::W, sh - H, SDL_max(0, sw - LayersPanel::W - Toolbox::W), H};
    }
    static bool contains(int sx, int sy, int sw, int sh) {
        SDL_Point p{sx, sy};
        SDL_Rect a = area(sw, sh);
        return SDL_PointInRect(&p, &a);
    }

    static SDL_Rect button(int i, int sw, int sh);
    // Index of the viewer button under screen point (sx, sy), -1 if none.
    static int buttonAt(int sx, int sy, int sw, int sh);

    // Frame strip: thumbnails scrolled `scroll` px to the left.
    int scroll = 0;
    SDL_Rect thumb(int frame, int sw, int sh) const;
    SDL_Rect label(int frame, int sw, int sh) const;  // the tile index under the thumbnail
    // Frame (of `count`) whose thumbnail or index is under screen point (sx, sy), -1 if none;
    // `onLabel` says which.
    int frameAt(int sx, int sy, int sw, int sh, int count, bool& onLabel) const;
    // Scroll the strip by `px` (positive: right), kept within the `count` frames.
    void scrollBy(int px, int sw, int count);
    // Scroll so frame `frame`'s thumbnail is fully in view.
    void scrollTo(int frame, int sw, int count);

    // Editing a frame's tile index: its label becomes a text field taking digits. Keyboard input
    // belongs to it until Enter saves or Esc cancels; a click anywhere saves. Blank means an
    // empty frame; numbers past the tileset's last tile become its last tile.
    WindowRef editing;     // the viewer whose frame is edited, none if not editing
    int editFrame = -1;
    std::string editText;  // the digits typed

    void beginEdit(std::vector<Tileset>& sets, int index, int frame);
    // Stop editing; with `keep`, the frame takes the typed index.
    void endEdit(std::vector<Tileset>& sets, bool keep);
    // Save, then edit the next (`dir` 1) or previous (-1) frame, wrapping around; it becomes the
    // viewer's current frame.
    void editNext(std::vector<Tileset>& sets, int dir);
    // Up / Down: the typed index plus `delta`, from blank (empty) to the tileset's last tile.
    void stepValue(const std::vector<Tileset>& sets, int delta);
    void onText(const char* s);  // typed characters (SDL_TEXTINPUT): digits only
    void onBackspace();

    // `selected`: index of the current selection, -1 if none. (mx, my): the mouse, for hover
    // highlights, when `hover` allows them.
    void draw(SDL_Renderer* r, int sw, int sh, const std::vector<Tileset>& sets, int selected,
              int mx, int my, bool hover);

private:
    // The strip follows the viewer's current frame: scrolled to it when it changes.
    WindowRef shown;
    int shownFrame = -1;

    static SDL_Rect strip(int sw, int sh);  // where the thumbnails are drawn
    void clampScroll(int sw, int count);
    // The tile index typed: EMPTY_TILE if blank; at most the last tile of `src`, if any.
    int editValue(const Tileset* src) const;
};
