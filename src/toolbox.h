// Tools, the toolbox along the left edge, and the HUD next to it.
#pragma once
#include <SDL.h>

struct Tileset;

// Select makes the Tileset or TileMap under the mouse the current selection; clicks pass through
// transparent pixels to the windows underneath. Brush and Eraser paint pixels in a Tileset, or
// through a TileMap into the Tileset tile under each of its cells.
// TileEdit picks a tile in a Tileset, then paints cells of a TileMap that uses that Tileset with it.
// Offset (O) drags the pixels of one Tileset tile around, wrapping within that tile.
enum class Tool { Select, Brush, Eraser, TileEdit, Offset };

// Thin vertical toolbox along the left edge of the screen, one button per tool.
struct Toolbox {
    static constexpr int W = 44, BTN = 36, GAP = 4;  // screen pixels
    static constexpr int ICON = 12, ICON_SCALE = 2;  // icons are ICON x ICON, each px drawn 2x2
    static constexpr Tool TOOLS[] = {Tool::Select, Tool::Brush, Tool::Eraser, Tool::TileEdit,
                                     Tool::Offset};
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
    };

    static bool contains(int sx) { return sx >= 0 && sx < W; }

    static SDL_Rect button(int i) {
        return SDL_Rect{(W - BTN) / 2, GAP + i * (BTN + GAP), BTN, BTN};
    }

    // Index of the button under screen point (sx, sy), or -1.
    static int buttonAt(int sx, int sy);

    // Brush color palette below the tool buttons: 2 columns x 4 rows of PALETTE swatches.
    static constexpr int SWATCH = 16, SWATCH_GAP = 4;  // 2 * SWATCH + SWATCH_GAP == BTN
    static SDL_Rect swatch(int i) {
        int top = GAP + COUNT * (BTN + GAP) + 2 * GAP;  // a little extra space after the tools
        return SDL_Rect{(W - BTN) / 2 + (i % 2) * (SWATCH + SWATCH_GAP),
                        top + (i / 2) * (SWATCH + SWATCH_GAP), SWATCH, SWATCH};
    }

    // Index (into PALETTE) of the swatch under screen point (sx, sy), or -1.
    static int swatchAt(int sx, int sy);

    // `hover` is the tool button under the mouse and `hoverSwatch` the swatch, -1 if none.
    static void draw(SDL_Renderer* r, int sh, Tool current, int hover, int hoverSwatch,
                     SDL_Color brush);
};

// Top-left HUD (right of the toolbox): zoom level and the current brush color, or with the
// TileEdit tool the picked tile (`pickSrc` is its tileset, nullptr when no tile is picked).
// `status`, if not nullptr, is a short message (such as SAVED) shown in a box below, in red
// when `statusError`.
void drawHud(SDL_Renderer* r, int zoom, SDL_Color brush, bool tileTool,
             const Tileset* pickSrc, int pickIndex, const char* status, bool statusError);
