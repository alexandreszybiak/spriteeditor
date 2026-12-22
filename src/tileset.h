// Tileset, TileMap and AnimationViewer windows: their data, and how they are created and edited.
#pragma once
#include <SDL.h>
#include <cstdlib>
#include <string>
#include <vector>

// A window placed in the world. (x, y) is its top-left corner in world pixels.
// A Tileset is a pixel canvas you paint in; a TileMap is a grid of cells, each showing one tile of a Tileset.
// An AnimationViewer refers to a Tileset and is one of its tiles in size: it shows the tile of its
// current frame.
struct Tileset {
    enum class Kind { Tileset = 0, TileMap = 1, AnimationViewer = 2 };  // values saved to files
    Kind kind = Kind::Tileset;
    int id = 0;  // counted per kind
    std::string name;  // shown in the title bar and the layers panel; renamed with F2
    // TileMap / AnimationViewer: id of the Tileset it uses (ids are stable, indices are not)
    int tilesetId = 0;
    int x = 0, y = 0, w = 0, h = 0;
    int tile = 16;  // tile size in pixels; w and h are whole multiples of it
    // What the window's content is multiplied with when drawn (its pixels are left as they are);
    // white shows it unchanged. A tilemap or viewer has its own, whatever its tileset's.
    SDL_Color overlay{255, 255, 255, 255};
    // TileMap only: one entry per cell, row by row (cols() * rows()). Each is the index of a tile
    // in the Tileset, counted row by row from its top-left tile; EMPTY_TILE shows nothing.
    std::vector<int> tiles;
    static constexpr int EMPTY_TILE = -1;
    // AnimationViewer only: one tile index per frame (same meaning as in `tiles`; never empty),
    // and the index of the frame shown, which is not saved.
    std::vector<int> frames;
    int frame = 0;
    // AnimationViewer playback (not saved): whether it steps through its frames on its own, and
    // the seconds since the current frame was shown.
    bool playing = false;
    float playClock = 0;
    std::vector<SDL_Color> pixels;  // RGBA bytes in memory order, matches SDL_PIXELFORMAT_RGBA32
    SDL_Texture* tex = nullptr;
    bool dirty = true;

    // Color `c` as this window shows it, through its overlay.
    SDL_Color overlaid(SDL_Color c) const {
        return SDL_Color{(Uint8)(c.r * overlay.r / 255), (Uint8)(c.g * overlay.g / 255),
                         (Uint8)(c.b * overlay.b / 255), c.a};
    }

    bool paintable() const { return kind == Kind::Tileset; }
    bool isMap() const { return kind == Kind::TileMap; }
    bool isViewer() const { return kind == Kind::AnimationViewer; }
    int cols() const { return w / tile; }  // size in tiles
    int rows() const { return h / tile; }
    int tileCount() const { return cols() * rows(); }

    // Tileset only: the pixels of tile `index`, in texture coordinates.
    SDL_Rect tileRect(int index) const {
        return SDL_Rect{index % cols() * tile, index / cols() * tile, tile, tile};
    }
    bool contains(int wx, int wy) const { return wx >= x && wx < x + w && wy >= y && wy < y + h; }

    // Column and row of the tile under world pixel (wx, wy); may lie outside the window.
    void cellAt(int wx, int wy, int& col, int& row) const;
    // Index of the tile under world pixel (wx, wy), counted row by row; -1 outside the window.
    int tileIndexAt(int wx, int wy) const;

    // TileMap / AnimationViewer: the tile index cell (col, row) shows (EMPTY_TILE if none); a
    // viewer's only cell, (0, 0), shows its current frame.
    int cellTile(int col, int row) const;

    // Whether world pixel (wx, wy) shows a non-transparent pixel of this window's content.
    // For a TileMap or AnimationViewer, `source` is the tileset it uses (nullptr if it no longer
    // exists).
    bool opaqueAt(int wx, int wy, const Tileset* source) const;

    // TileMap / AnimationViewer: the pixel of `source` (the tileset it uses) shown at world pixel (wx, wy), in
    // `source`'s texture coordinates. False where nothing is shown: outside the map, on an empty
    // cell, or when `source` is missing or has another tile size.
    bool sourcePixel(int wx, int wy, const Tileset* source, int& tx, int& ty) const;

    void set(int wx, int wy, SDL_Color c);

    // TileMap: make cell (col, row) show tile `index`. AnimationViewer: make its current frame
    // show it (its only cell is (0, 0)).
    void setCell(int col, int row, int index);

    // Bresenham line from (x0, y0) to (x1, y1), calling plot(x, y) on each point, so fast
    // strokes have no gaps.
    template <class Plot>
    static void forLine(int x0, int y0, int x1, int y1, Plot plot) {
        int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        for (;;) {
            plot(x0, y0);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    // Tileset: a copy of tile `index`'s pixels, row by row (tile * tile of them).
    std::vector<SDL_Color> tilePixels(int index) const;
    // Tileset: make tile `index` show `original` (as tilePixels gave it) shifted by (dx, dy)
    // pixels, wrapping around within the tile: pixels pushed off one edge come back on the other.
    void offsetTile(int index, const std::vector<SDL_Color>& original, int dx, int dy);

    // Tileset: replace tile `index`'s pixels with `source` (as tilePixels gives them); nothing
    // happens if they are from a tile of another size.
    void setTilePixels(int index, const std::vector<SDL_Color>& source) { offsetTile(index, source, 0, 0); }
    // Tileset: turn tile `index` 90 degrees clockwise, or flip it left to right.
    void rotateTile(int index);
    void mirrorTile(int index);

    // Tileset: paint a line of pixels between two world pixels.
    void line(int x0, int y0, int x1, int y1, SDL_Color c);

    // The pixels a paint bucket or magic wand click at world pixel (wx, wy) acts on, as indices
    // into `source.pixels` (a pixel shown several times may be listed more than once): the ones
    // `fill` and `fillThrough` below describe. `source`: the tileset itself, or for a TileMap /
    // AnimationViewer the one it uses.
    std::vector<int> similarPixels(const Tileset& source, int wx, int wy, bool contiguous,
                                   bool oneTile) const;

    // Paint bucket. Tileset: from world pixel (wx, wy), give `c` to the pixels the same color
    // as that one: with `contiguous`, those connected to it through same-colored neighbors (up,
    // down, left, right); otherwise every such pixel. Within the tile under (wx, wy) with
    // `oneTile`, else within the whole tileset. Fully transparent pixels all count as one color.
    void fill(int wx, int wy, SDL_Color c, bool contiguous, bool oneTile);
    // TileMap / AnimationViewer: the same over the pixels it shows (with `oneTile`, those of the
    // cell under (wx, wy)), painted into `source`, the tileset it uses (each pixel lands on the
    // tile its cell shows; empty cells stop the fill). Colors are compared as they were before
    // the fill, even where a tile is shown more than once.
    void fillThrough(Tileset& source, int wx, int wy, SDL_Color c, bool contiguous,
                     bool oneTile) const;

    // The color of the pixel this window shows at world pixel (wx, wy) (`source`: as for
    // opaqueAt). False where it shows none.
    bool colorAt(int wx, int wy, const Tileset* source, SDL_Color& out) const;

    // TileMap / AnimationViewer: set every cell on the line between the cells under two world
    // pixels to `index`.
    void lineCells(int x0, int y0, int x1, int y1, int index);

    // TileMap / AnimationViewer: paint a line of pixels between two world pixels into `source`, the tileset it
    // uses: each pixel lands on the tile its cell shows. Pixels over empty cells are skipped.
    void lineThrough(Tileset& source, int x0, int y0, int x1, int y1, SDL_Color c) const;
};

// Add a tileset of `cols` x `rows` tiles of `tile` x `tile` pixels, top-left at world (wx, wy).
bool createTileset(SDL_Renderer* r, std::vector<Tileset>& sets, int id, int wx, int wy,
                   int tile, int cols, int rows);

// Tileset only: create the streaming texture its w x h pixels are drawn from, and mark it dirty
// so they get uploaded. False (and logged) if SDL fails.
bool createTexture(SDL_Renderer* r, Tileset& t);

// Add an empty tilemap window of `cols` x `rows` cells using tileset `tilesetId`, whose tiles are
// `tile` px, top-left at world (wx, wy). It has no pixels or textures of its own: it draws from
// the tileset's texture.
void createTileMap(std::vector<Tileset>& sets, int id, int wx, int wy, int tilesetId, int tile,
                   int cols, int rows);

// Add an animation viewer using tileset `tilesetId`, whose tiles are `tile` px, top-left at world
// (wx, wy): one tile in size, with one empty frame. Like a tilemap, it has no pixels or texture
// of its own.
void createAnimationViewer(std::vector<Tileset>& sets, int id, int wx, int wy, int tilesetId,
                           int tile);

// Paint bucket over every tileset: give `to` to all their pixels colored `from` (fully
// transparent pixels all count as one color).
void replaceColor(std::vector<Tileset>& sets, SDL_Color from, SDL_Color to);

// Indices of the pixels of tileset `t` colored `c` (fully transparent pixels all count as one).
std::vector<int> pixelsColored(const Tileset& t, SDL_Color c);

// The tileset with this id, or nullptr if there is none.
const Tileset* findTileset(const std::vector<Tileset>& sets, int id);
Tileset* findTileset(std::vector<Tileset>& sets, int id);

// A stable reference to a window (indices change when windows are reordered, ids do not).
struct WindowRef {
    Tileset::Kind kind = Tileset::Kind::Tileset;
    int id = 0;  // 0: none (ids start at 1)
    explicit operator bool() const { return id != 0; }
};

// Index of the window `ref` names, or -1 if there is none.
int findWindow(const std::vector<Tileset>& sets, WindowRef ref);

// Remove window `index`. A tileset takes with it every tilemap and animation viewer that uses it.
// Indices of the windows after it change.
void deleteWindow(std::vector<Tileset>& sets, int index);

// Index of the topmost window with a non-transparent content pixel at world pixel (wx, wy),
// or -1. Transparent pixels and empty cells let the windows underneath be picked.
int pickWindow(const std::vector<Tileset>& sets, int wx, int wy);

// Resizing a Tileset or TileMap to `cols` x `rows` tiles with its top-left corner at world (x, y),
// which must lie a whole number of its tiles away from where it is. Content keeps its place in
// the world: what falls outside the new size is cropped, new space is transparent / empty.

// The index tile `index` of a tileset gets when it goes from oldCols x oldRows tiles to newCols x
// newRows, its top-left tile moving by (dCol, dRow) tiles; EMPTY_TILE if that tile is cropped
// (or `index` was not a tile of it).
int remapTileIndex(int index, int oldCols, int oldRows, int dCol, int dRow, int newCols, int newRows);

// What a resize would lose. `tiles`: for a tileset, cropped tiles that have a non-transparent
// pixel; for a tilemap, cropped cells that show a tile. `cells`: for a tileset, the cells of the
// tilemaps and the frames of the animation viewers using it that show a cropped tile (they
// become empty).
struct ResizeLoss {
    int tiles = 0, cells = 0;
    bool any() const { return tiles > 0 || cells > 0; }
};
ResizeLoss resizeLoss(const std::vector<Tileset>& sets, int index, int x, int y, int cols, int rows);

// Resize window `index` (a Tileset or TileMap). A tileset gets a new texture, and the tilemaps and
// viewers using it are remapped so they keep showing the same tiles. False (and unchanged) if it
// cannot be resized or SDL fails.
bool resizeWindow(SDL_Renderer* r, std::vector<Tileset>& sets, int index, int x, int y,
                  int cols, int rows);
