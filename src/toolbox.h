// Tools, the toolbox along the left edge, the tool property bar along the top, and the HUD.
#pragma once
#include <SDL.h>
#include "config.h"

struct Tileset;

// Move (select / move) makes the window under the mouse the current selection, and a drag moves
// it; clicks pass through transparent pixels to the windows underneath. It is the only tool that
// moves windows. Brush and Eraser paint pixels in a Tileset, or
// through a TileMap into the Tileset tile under each of its cells.
// TileEdit picks a tile in a Tileset, then paints cells of a TileMap that uses that Tileset with it.
// Offset (O) drags the pixels of one Tileset tile around, wrapping within that tile.
// Fill (F) is the paint bucket: a click recolors the area of same-colored pixels under it (see
// Tileset::fill), with the Contiguous option of the property bar.
// Wand (W) is the magic wand: a click selects the pixels the paint bucket would recolor (see
// PixelSelection), with the same options.
enum class Tool { Move, Brush, Eraser, TileEdit, Offset, Fill, Wand };

// Whether the tool has the Contiguous and scope options, which such tools share.
inline bool hasFillOptions(Tool t) { return t == Tool::Fill || t == Tool::Wand; }

// Thin vertical toolbox along the left edge of the screen, one button per tool.
struct Toolbox {
    static constexpr int W = 44, BTN = 36, GAP = 4;  // screen pixels
    static constexpr int ICON = 12, ICON_SCALE = 2;  // icons are ICON x ICON, each px drawn 2x2
    static constexpr Tool TOOLS[] = {Tool::Move, Tool::Brush, Tool::Eraser, Tool::TileEdit,
                                     Tool::Offset, Tool::Fill, Tool::Wand};
    static constexpr int COUNT = (int)(sizeof TOOLS / sizeof TOOLS[0]);
    // Icon bitmaps. '#': outline, 's': arrow fill, 'h': handle, 'c': current brush color,
    // 'w': eraser body, 'p': eraser tip, 't': picked tile, 'g': other tiles, '.': empty.
    static constexpr const char* ICONS[COUNT][ICON] = {
        {"#...........", "##..........", "#s#.........", "#ss#........",
         "#sss#.......", "#ssss#......", "#sssss#.....", "#ssssss#....",
         "#ss#####....", "#s#.#ss#....", "##...#ss#...", "......##...."},
        {"..........hh", ".........hhh", "........hhh.", ".......hhh..",
         "......hhh...", ".....###....", "....###.....", "...ccc......",
         "..cccc......", ".cccc.......", ".ccc........", "cc.........."},
        {"........##..", ".......#ww#.", "......#wwww#", ".....#wwww#.",
         "....#wwww#..", "...#wwww#...", "..##www#....", ".#pp#w#.....",
         "#pppp#......", "#ppp#.......", ".#p#........", "..#........."},
        {"###########.", "#tttt#gggg#.", "#tttt#gggg#.", "#tttt#gggg#.",
         "#tttt#gggg#.", "###########.", "#gggg#tttt#.", "#gggg#tttt#.",
         "#gggg#tttt#.", "#gggg#tttt#.", "###########.", "............"},
        {"gggggggggggg", "g....##....g", "g...####...g", "g....##....g",
         "g.#..##..#.g", "g##########g", "g##########g", "g.#..##..#.g",
         "g....##....g", "g...####...g", "g....##....g", "gggggggggggg"},
        {"....##......", "...#..#.....", "...#..#.....", "..########..",
         ".#cccccccc#.", ".#ssssssss#c", ".#ssssssss#c", "..#ssssss#.c",
         "..#ssssss#.c", "..#ssssss#..", "...######...", "............"},
        {".......t....", "...t...t...t", "....t.....t.", ".......##...",
         ".tt...###.tt", ".....hhh....", "....hhh.t...", "...hhh...t..",
         "..hhh.......", ".hhh........", "hhh.........", "hh.........."},
    };
    // Names shown in the property bar, one per tool.
    static constexpr const char* NAMES[COUNT] = {"Select / Move", "Brush", "Eraser", "Tile Edit",
                                                 "Offset", "Paint Bucket", "Magic Wand"};

    static bool contains(int sx) { return sx >= 0 && sx < W; }

    static SDL_Rect button(int i) {
        return SDL_Rect{(W - BTN) / 2, MENU_BAR_H + GAP + i * (BTN + GAP), BTN, BTN};
    }

    // Index of the button under screen point (sx, sy), or -1.
    static int buttonAt(int sx, int sy);

    // Brush color palette below the tool buttons: 2 columns x 4 rows of PALETTE swatches.
    static constexpr int SWATCH = 16, SWATCH_GAP = 4;  // 2 * SWATCH + SWATCH_GAP == BTN
    static SDL_Rect swatch(int i) {
        int top = MENU_BAR_H + GAP + COUNT * (BTN + GAP) + 2 * GAP;  // extra space after the tools
        return SDL_Rect{(W - BTN) / 2 + (i % 2) * (SWATCH + SWATCH_GAP),
                        top + (i / 2) * (SWATCH + SWATCH_GAP), SWATCH, SWATCH};
    }

    // Index (into PALETTE) of the swatch under screen point (sx, sy), or -1.
    static int swatchAt(int sx, int sy);

    // `hover` is the tool button under the mouse and `hoverSwatch` the swatch, -1 if none.
    static void draw(SDL_Renderer* r, int sh, Tool current, int hover, int hoverSwatch,
                     SDL_Color brush);
};

// Fill `s` with palette color `c`: ringed in white (2px, around it) when it is the current one,
// else with a thin edge, brighter when hovered.
void drawSwatch(SDL_Renderer* r, const SDL_Rect& s, SDL_Color c, bool current, bool hovered);

// What the paint bucket and magic wand may reach: the tile clicked, the window clicked (a tileset, or the
// pixels a tilemap shows), or every tileset (all pixels of the clicked color, in all of them).
enum class FillScope { Tile, TileSet, All };

// Tool property bar along the top of the screen (under the menu bar), between the toolbox and the
// layers panel: the current tool's name, then its options (Fill and Wand: a Contiguous checkbox, disabled with the All
// scope, and Tile / TileSet / All radio buttons for the scope; Select / Move: a Snap checkbox,
// to move windows by whole tiles rather than by pixels).
struct PropertyBar {
    static constexpr int Y = MENU_BAR_H, H = 32, PAD = 10;  // screen pixels
    static constexpr int BOX = TEXT_H + 2;  // checkbox and radio button size
    static constexpr int SCOPE_COUNT = 3;
    static constexpr const char* SCOPE_NAMES[SCOPE_COUNT] = {"Tile", "TileSet", "All"};
    // Items of the bar, as itemAt returns them: the Contiguous checkbox, then the scope buttons
    // (ITEM_SCOPE + (int)scope), then the Snap checkbox.
    static constexpr int ITEM_CONTIGUOUS = 0, ITEM_SCOPE = 1, ITEM_SNAP = ITEM_SCOPE + SCOPE_COUNT;
    static constexpr int ITEM_COUNT = ITEM_SNAP + 1;

    // The bar on a screen `sw` pixels wide.
    static SDL_Rect bar(int sw);
    static bool contains(int sx, int sy, int sw) {
        SDL_Point p{sx, sy};
        SDL_Rect b = bar(sw);
        return SDL_PointInRect(&p, &b);
    }
    // The item's clickable area (control and label); empty for tools without it.
    static SDL_Rect itemRect(Tool current, int item);
    // The item under screen (sx, sy), -1 if none.
    static int itemAt(Tool current, int sx, int sy);

    // `hover`: the item under the mouse, -1 if none.
    static void draw(SDL_Renderer* r, int sw, Tool current, bool contiguous, FillScope scope,
                     bool snap, int hover);
};

// Top-left HUD (right of the toolbox, under the property bar): zoom level and the current brush
// color, or with the TileEdit tool the picked tile (`pickSrc` is its tileset, nullptr when no
// tile is picked).
// `status`, if not nullptr, is a short message (such as SAVED) shown in a box below, in red
// when `statusError`.
void drawHud(SDL_Renderer* r, int zoom, SDL_Color brush, bool tileTool,
             const Tileset* pickSrc, int pickIndex, const char* status, bool statusError);
