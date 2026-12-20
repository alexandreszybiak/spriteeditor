// SpriteEditor: infinite grid canvas with pan, zoom and pixel tilesets you can paint in.
// Controls:
//   Pan:     middle-drag, right-drag, or hold Space + left-drag; arrow keys
//   Zoom:    integer levels 1x-8x; mouse wheel (around the cursor); +/- keys (around screen center)
//   Menu:    right-click (without dragging) > Add Tileset, which asks for the tile size and the
//            tileset size in tiles (Tab / click: next field, Up/Down: +-1, Enter: create, Esc: cancel)
//            right-click > Add TileMap, which asks which existing tileset the tilemap uses
//            (Up/Down or click: select, double-click / Enter: create, Esc: cancel)
//   Tools:   toolbox on the left edge; B: brush, E: eraser, T: tile edit
//   Paint:   left-drag inside a tileset (brush paints, eraser clears to transparent)
//            1-8: pick brush color
//   Tiles:   with tile edit, left-click a tile in a tileset to pick it, then left-drag inside a
//            tilemap that uses that tileset to place it
//   Home:   reset view        F11: toggle fullscreen        Esc: close menu / quit
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

constexpr int   MIN_ZOOM       = 1;
constexpr int   MAX_ZOOM       = 8;
constexpr float GRID_STEP      = 16.0f;  // minor grid spacing in world units (fixed at every zoom)
constexpr int   MAJOR_EVERY    = 8;      // a major line every N minor lines
constexpr float KEY_PAN_SPEED  = 800.0f; // screen px per second
constexpr int   MAX_TILE_SIZE  = 256;    // New Tileset dialog limits
constexpr int   MAX_TILES      = 256;    // per side
constexpr int   MAX_TILESET_PX = 4096;   // per side, so the texture fits on any GPU
constexpr int   TILEMAP_TILES  = 16;     // new tilemap size in tiles per side (placeholder)
constexpr int   CHECKER        = 4;      // transparency checkerboard cell size in tileset pixels
constexpr int   DRAG_THRESHOLD = 4;      // right-button movement (px) before a click becomes a pan
constexpr int   FONT_SCALE     = 2;      // HUD/menu text: each font pixel is this many screen px
// Tileset window frame, in screen pixels (stays the same size at every zoom).
constexpr int   FRAME_BORDER   = 4;      // left, right and bottom edges
constexpr int   TITLE_H        = 24;     // top bar: drag it to move the tileset
constexpr SDL_Color FRAME_COLOR        = { 58,  96, 168, 255};
constexpr SDL_Color FRAME_COLOR_ACTIVE = { 84, 130, 214, 255};  // hovered or being dragged
constexpr SDL_Color ERASE_COLOR        ={  0,   0,   0,   0};  // what the eraser paints

static const SDL_Color PALETTE[8] = {
    {  0,   0,   0, 255}, {255, 255, 255, 255}, {220,  60,  60, 255}, {240, 150,  50, 255},
    {240, 220,  70, 255}, { 80, 190,  90, 255}, { 70, 120, 220, 255}, {150,  80, 200, 255},
};

// Camera: (x, y) is the world point shown at the screen's top-left corner.
struct Camera {
    float x = 0, y = 0;
    int zoom = 1;  // integer magnification: 1 world pixel = `zoom` screen pixels

    float toScreenX(float wx) const { return (wx - x) * zoom; }
    float toScreenY(float wy) const { return (wy - y) * zoom; }
    float toWorldX(float sx)  const { return sx / zoom + x; }
    float toWorldY(float sy)  const { return sy / zoom + y; }

    // Step the zoom level by `steps`, keeping the world point under screen (sx, sy) fixed.
    void zoomAt(float sx, float sy, int steps) {
        float wx = toWorldX(sx), wy = toWorldY(sy);
        zoom = SDL_clamp(zoom + steps, MIN_ZOOM, MAX_ZOOM);
        x = wx - sx / zoom;
        y = wy - sy / zoom;
    }

    // Put world origin at the screen center at zoom 1.
    void reset(int w, int h) {
        zoom = 1;
        x = -w / 2.0f;
        y = -h / 2.0f;
    }
};

// A window placed in the world. (x, y) is its top-left corner in world pixels.
// A Tileset is a pixel canvas you paint in; a TileMap is a grid of cells, each showing one tile of a Tileset.
struct Tileset {
    enum class Kind { Tileset, TileMap };
    Kind kind = Kind::Tileset;
    int id = 0;  // shown in the title bar, counted per kind
    int tilesetId = 0;  // TileMap only: id of the Tileset it uses (ids are stable, indices are not)
    int x = 0, y = 0, w = 0, h = 0;
    int tile = 16;  // tile size in pixels; w and h are whole multiples of it
    // TileMap only: one entry per cell, row by row (cols() * rows()). Each is the index of a tile
    // in the Tileset, counted row by row from its top-left tile; EMPTY_TILE shows nothing.
    std::vector<int> tiles;
    static constexpr int EMPTY_TILE = -1;
    std::vector<SDL_Color> pixels;  // RGBA bytes in memory order, matches SDL_PIXELFORMAT_RGBA32
    SDL_Texture* tex = nullptr;
    SDL_Texture* checker = nullptr;  // transparency checkerboard, one texel per CHECKER cell
    bool dirty = true;

    bool paintable() const { return kind == Kind::Tileset; }
    int cols() const { return w / tile; }  // size in tiles
    int rows() const { return h / tile; }
    int tileCount() const { return cols() * rows(); }

    // Tileset only: the pixels of tile `index`, in texture coordinates.
    SDL_Rect tileRect(int index) const {
        return SDL_Rect{index % cols() * tile, index / cols() * tile, tile, tile};
    }
    bool contains(int wx, int wy) const { return wx >= x && wx < x + w && wy >= y && wy < y + h; }

    // Column and row of the tile under world pixel (wx, wy); may lie outside the window.
    void cellAt(int wx, int wy, int& col, int& row) const {
        col = (int)std::floor((float)(wx - x) / tile);
        row = (int)std::floor((float)(wy - y) / tile);
    }
    // Index of the tile under world pixel (wx, wy), counted row by row; -1 outside the window.
    int tileIndexAt(int wx, int wy) const {
        if (!contains(wx, wy)) return -1;
        int col, row;
        cellAt(wx, wy, col, row);
        return row * cols() + col;
    }

    void set(int wx, int wy, SDL_Color c) {
        if (!paintable() || !contains(wx, wy)) return;
        pixels[(wy - y) * w + (wx - x)] = c;
        dirty = true;
    }

    // TileMap only: make cell (col, row) show tile `index`.
    void setCell(int col, int row, int index) {
        if (paintable() || col < 0 || row < 0 || col >= cols() || row >= rows()) return;
        tiles[(size_t)row * cols() + col] = index;
    }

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

    // Tileset: paint a line of pixels between two world pixels.
    void line(int x0, int y0, int x1, int y1, SDL_Color c) {
        forLine(x0, y0, x1, y1, [&](int px, int py) { set(px, py, c); });
    }

    // TileMap: set every cell on the line between the cells under two world pixels to `index`.
    void lineCells(int x0, int y0, int x1, int y1, int index) {
        int c0, r0, c1, r1;
        cellAt(x0, y0, c0, r0);
        cellAt(x1, y1, c1, r1);
        forLine(c0, r0, c1, r1, [&](int col, int row) { setCell(col, row, index); });
    }
};

// Add a tileset of `cols` x `rows` tiles of `tile` x `tile` pixels, top-left at world (wx, wy).
static bool createTileset(SDL_Renderer* r, std::vector<Tileset>& sets, int id, int wx, int wy,
                          int tile, int cols, int rows) {
    Tileset t;
    t.id = id;
    t.x = wx; t.y = wy; t.tile = tile; t.w = tile * cols; t.h = tile * rows;
    t.pixels.assign((size_t)t.w * t.h, SDL_Color{0, 0, 0, 0});
    t.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, t.w, t.h);

    // The checkerboard is a tiny texture stretched over the canvas (nearest-neighbour scaling),
    // so a big tileset costs one copy per frame instead of thousands of rects.
    int cw = (t.w + CHECKER - 1) / CHECKER, ch = (t.h + CHECKER - 1) / CHECKER;
    t.checker = t.tex ? SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, cw, ch)
                      : nullptr;
    if (!t.tex || !t.checker) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyTexture(t.tex);
        return false;
    }
    std::vector<SDL_Color> cells((size_t)cw * ch);
    for (int cy = 0; cy < ch; ++cy)
        for (int cx = 0; cx < cw; ++cx)
            cells[(size_t)cy * cw + cx] = (cx + cy) % 2 ? SDL_Color{58, 58, 66, 255}
                                                        : SDL_Color{70, 70, 78, 255};
    SDL_UpdateTexture(t.checker, nullptr, cells.data(), cw * (int)sizeof(SDL_Color));
    SDL_SetTextureBlendMode(t.tex, SDL_BLENDMODE_BLEND);
    sets.push_back(std::move(t));
    return true;
}

// Add an empty tilemap window using tileset `tilesetId`, whose tiles are `tile` px, top-left at
// world (wx, wy). It has no pixels or textures of its own: it draws from the tileset's texture.
static void createTileMap(std::vector<Tileset>& sets, int id, int wx, int wy, int tilesetId, int tile) {
    Tileset t;
    t.kind = Tileset::Kind::TileMap;
    t.id = id;
    t.tilesetId = tilesetId;
    t.x = wx; t.y = wy; t.tile = tile;
    t.w = t.h = tile * TILEMAP_TILES;
    t.dirty = false;
    t.tiles.assign((size_t)t.tileCount(), Tileset::EMPTY_TILE);
    sets.push_back(std::move(t));
}

// The tileset with this id, or nullptr if there is none.
static const Tileset* findTileset(const std::vector<Tileset>& sets, int id) {
    for (const Tileset& t : sets)
        if (t.paintable() && t.id == id) return &t;
    return nullptr;
}

// Screen rect covering world rect (wx, wy, ww, wh); edges rounded so adjacent rects meet exactly.
static SDL_Rect worldRect(const Camera& cam, int wx, int wy, int ww, int wh) {
    int x0 = (int)std::lround(cam.toScreenX((float)wx));
    int y0 = (int)std::lround(cam.toScreenY((float)wy));
    int x1 = (int)std::lround(cam.toScreenX((float)(wx + ww)));
    int y1 = (int)std::lround(cam.toScreenY((float)(wy + wh)));
    return SDL_Rect{x0, y0, x1 - x0, y1 - y0};
}

// Screen-space parts of a tileset window.
struct TilesetLayout {
    SDL_Rect body;   // the pixel canvas
    SDL_Rect frame;  // whole window, including title bar and borders
    SDL_Rect title;  // drag handle
};

static TilesetLayout layoutOf(const Camera& cam, const Tileset& t) {
    TilesetLayout l;
    l.body  = worldRect(cam, t.x, t.y, t.w, t.h);
    l.frame = {l.body.x - FRAME_BORDER, l.body.y - TITLE_H,
               l.body.w + 2 * FRAME_BORDER, l.body.h + TITLE_H + FRAME_BORDER};
    l.title = {l.frame.x, l.frame.y, l.frame.w, TITLE_H};
    return l;
}

enum class Part { None, Title, Body, Border };
struct Hit { int index = -1; Part part = Part::None; };

// Topmost tileset window under screen point (sx, sy), and which part of it was hit.
static Hit hitTest(const std::vector<Tileset>& sets, const Camera& cam, int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = (int)sets.size() - 1; i >= 0; --i) {
        TilesetLayout l = layoutOf(cam, sets[i]);
        if (!SDL_PointInRect(&p, &l.frame)) continue;
        if (SDL_PointInRect(&p, &l.title)) return {i, Part::Title};
        if (SDL_PointInRect(&p, &l.body))  return {i, Part::Body};
        return {i, Part::Border};
    }
    return {};
}

static void drawText(SDL_Renderer* r, const char* text, int x, int y, int scale);

// Draw a window. For a TileMap, `source` is the tileset it uses (nullptr if it no longer exists).
static void drawTileset(SDL_Renderer* r, const Camera& cam, const Tileset& t, const Tileset* source,
                        int sw, int sh, bool active) {
    TilesetLayout l = layoutOf(cam, t);
    const SDL_Rect& dst = l.body;
    SDL_Rect screen{0, 0, sw, sh};
    if (!SDL_HasIntersection(&l.frame, &screen)) return;

    // Window frame: drop shadow, colored border with a thick title bar, title text.
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 80);
    SDL_Rect shadow{l.frame.x + 4, l.frame.y + 4, l.frame.w, l.frame.h};
    SDL_RenderFillRect(r, &shadow);
    SDL_Color fc = active ? FRAME_COLOR_ACTIVE : FRAME_COLOR;
    SDL_SetRenderDrawColor(r, fc.r, fc.g, fc.b, 255);
    SDL_RenderFillRect(r, &l.frame);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 40);  // subtle highlight along the top edge
    SDL_RenderDrawLine(r, l.frame.x, l.frame.y, l.frame.x + l.frame.w - 1, l.frame.y);

    char title[48];
    if (t.paintable()) std::snprintf(title, sizeof title, "Tileset %d", t.id);
    else               std::snprintf(title, sizeof title, "TileMap %d - Tileset %d", t.id, t.tilesetId);
    SDL_Rect clip{l.title.x + 6, l.title.y, SDL_max(0, l.title.w - 12), l.title.h};
    SDL_RenderSetClipRect(r, &clip);  // long titles get cut off at small zoom
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, title, l.title.x + 8, l.title.y + (TITLE_H - 7 * FONT_SCALE) / 2, FONT_SCALE);
    SDL_RenderSetClipRect(r, nullptr);

    if (t.paintable()) {
        // Checkerboard behind the pixels so transparent areas are visible. Its last row/column of
        // cells may stick out past the canvas when the size isn't a multiple of CHECKER: clip it.
        int cw = (t.w + CHECKER - 1) / CHECKER, ch = (t.h + CHECKER - 1) / CHECKER;
        SDL_Rect checkerDst = worldRect(cam, t.x, t.y, cw * CHECKER, ch * CHECKER);
        SDL_RenderSetClipRect(r, &dst);
        SDL_RenderCopy(r, t.checker, nullptr, &checkerDst);
        SDL_RenderSetClipRect(r, nullptr);

        SDL_RenderCopy(r, t.tex, nullptr, &dst);
    } else {
        // TileMap: each cell shows the tile of `source` its index points at.
        SDL_SetRenderDrawColor(r, 36, 36, 44, 255);
        SDL_RenderFillRect(r, &dst);
        if (source && source->tile == t.tile) {
            // Only the cells on screen.
            int c0 = SDL_max(0, (int)std::floor((cam.toWorldX(0) - t.x) / t.tile));
            int r0 = SDL_max(0, (int)std::floor((cam.toWorldY(0) - t.y) / t.tile));
            int c1 = SDL_min(t.cols() - 1, (int)std::floor((cam.toWorldX((float)sw) - t.x) / t.tile));
            int r1 = SDL_min(t.rows() - 1, (int)std::floor((cam.toWorldY((float)sh) - t.y) / t.tile));
            const int count = source->tileCount();
            for (int row = r0; row <= r1; ++row)
                for (int col = c0; col <= c1; ++col) {
                    int index = t.tiles[(size_t)row * t.cols() + col];
                    if (index < 0 || index >= count) continue;  // empty
                    SDL_Rect src = source->tileRect(index);
                    SDL_Rect cell = worldRect(cam, t.x + col * t.tile, t.y + row * t.tile, t.tile, t.tile);
                    SDL_RenderCopy(r, source->tex, &src, &cell);
                }
        }
    }

    // Tile boundaries inside the canvas; skipped when tiles are too small on screen to see.
    if (t.tile * cam.zoom < 4) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 28);
    const int step = t.tile;
    for (int gx = step; gx < t.w; gx += step) {
        int sx = (int)std::lround(cam.toScreenX((float)(t.x + gx)));
        SDL_RenderDrawLine(r, sx, dst.y, sx, dst.y + dst.h - 1);
    }
    for (int gy = step; gy < t.h; gy += step) {
        int sy = (int)std::lround(cam.toScreenY((float)(t.y + gy)));
        SDL_RenderDrawLine(r, dst.x, sy, dst.x + dst.w - 1, sy);
    }
}

static void lineColor(SDL_Renderer* r, long long index, bool vertical) {
    if (index == 0) {                       // world axes
        if (vertical) SDL_SetRenderDrawColor(r, 90, 200, 110, 150);  // y axis
        else          SDL_SetRenderDrawColor(r, 220, 90, 90, 150);   // x axis
    } else if (index % MAJOR_EVERY == 0) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 40);
    } else {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 14);
    }
}

static void drawGrid(SDL_Renderer* r, const Camera& cam, int w, int h) {
    // Fixed world spacing: lines stay put and simply spread apart as you zoom in.
    const float step = GRID_STEP;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    long long first = (long long)std::floor(cam.x / step);
    long long last  = (long long)std::ceil(cam.toWorldX((float)w) / step);
    for (long long i = first; i <= last; ++i) {
        float sx = std::round(cam.toScreenX(i * step));
        lineColor(r, i, true);
        SDL_RenderDrawLineF(r, sx, 0, sx, (float)h);
    }

    first = (long long)std::floor(cam.y / step);
    last  = (long long)std::ceil(cam.toWorldY((float)h) / step);
    for (long long i = first; i <= last; ++i) {
        float sy = std::round(cam.toScreenY(i * step));
        lineColor(r, i, false);
        SDL_RenderDrawLineF(r, 0, sy, (float)w, sy);
    }
}

// Tiny 5x7 bitmap font: digits, A-Z, 'x' and '-'. Each row's low 5 bits, MSB = left.
// Lowercase letters without their own glyph are drawn as uppercase.
struct Glyph { char c; Uint8 rows[7]; };
static const Glyph FONT[] = {
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}}, {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}}, {'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}}, {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}}, {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}}, {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}}, {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}}, {'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}}, {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}}, {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}}, {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}}, {'N', {0x11,0x11,0x19,0x15,0x13,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}}, {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}}, {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y', {0x11,0x11,0x11,0x0A,0x04,0x04,0x04}}, {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {'x', {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}}, {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
};

static const Glyph* findGlyph(char c) {
    for (const Glyph& g : FONT) if (g.c == c) return &g;
    if (c >= 'a' && c <= 'z') return findGlyph((char)(c - 'a' + 'A'));
    return nullptr;  // space and anything unknown: blank
}

static int textWidth(const char* text, int scale) { return (int)SDL_strlen(text) * 6 * scale - scale; }

// Draw `text` with its top-left at (x, y) in the current draw color; each font pixel is `scale` px.
static void drawText(SDL_Renderer* r, const char* text, int x, int y, int scale) {
    for (; *text; ++text, x += 6 * scale) {
        const Glyph* g = findGlyph(*text);
        if (!g) continue;
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (g->rows[row] & (0x10 >> col)) {
                    SDL_Rect px{x + col * scale, y + row * scale, scale, scale};
                    SDL_RenderFillRect(r, &px);
                }
    }
}

// Brush and Eraser paint pixels in a Tileset. TileEdit picks a tile in a Tileset, then paints
// cells of a TileMap that uses that Tileset with it.
enum class Tool { Brush, Eraser, TileEdit };

constexpr SDL_Color TILE_PICK_COLOR = {250, 200, 70, 255};  // outline of the picked tile

// Thin vertical toolbox along the left edge of the screen, one button per tool.
struct Toolbox {
    static constexpr int W = 44, BTN = 36, GAP = 4;  // screen pixels
    static constexpr int ICON = 12, ICON_SCALE = 2;  // icons are ICON x ICON, each px drawn 2x2
    static constexpr Tool TOOLS[] = {Tool::Brush, Tool::Eraser, Tool::TileEdit};
    static constexpr int COUNT = (int)(sizeof TOOLS / sizeof TOOLS[0]);
    // Icon bitmaps. '#': outline, 'h': handle, 'c': current brush color, 'w': eraser body,
    // 'p': eraser tip, 't': picked tile, 'g': other tiles, '.': empty.
    static constexpr const char* ICONS[COUNT][ICON] = {
        {"..........hh", ".........hhh", "........hhh.", ".......hhh..",
         "......hhh...", ".....###....", "....###.....", "...ccc......",
         "..cccc......", ".cccc.......", ".ccc........", "cc.........."},
        {"........##..", ".......#ww#.", "......#wwww#", ".....#wwww#.",
         "....#wwww#..", "...#wwww#...", "..##www#....", ".#pp#w#.....",
         "#pppp#......", "#ppp#.......", ".#p#........", "..#........."},
        {"###########.", "#tttt#gggg#.", "#tttt#gggg#.", "#tttt#gggg#.",
         "#tttt#gggg#.", "###########.", "#gggg#tttt#.", "#gggg#tttt#.",
         "#gggg#tttt#.", "#gggg#tttt#.", "###########.", "............"},
    };

    static bool contains(int sx) { return sx >= 0 && sx < W; }

    static SDL_Rect button(int i) {
        return SDL_Rect{(W - BTN) / 2, GAP + i * (BTN + GAP), BTN, BTN};
    }

    // Index of the button under screen point (sx, sy), or -1.
    static int buttonAt(int sx, int sy) {
        SDL_Point p{sx, sy};
        for (int i = 0; i < COUNT; ++i) {
            SDL_Rect b = button(i);
            if (SDL_PointInRect(&p, &b)) return i;
        }
        return -1;
    }

    static void draw(SDL_Renderer* r, int sh, Tool current, int hover, SDL_Color brush) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_Rect bar{0, 0, W, sh};
        SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
        SDL_RenderFillRect(r, &bar);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
        SDL_RenderDrawLine(r, W - 1, 0, W - 1, sh - 1);

        for (int i = 0; i < COUNT; ++i) {
            SDL_Rect b = button(i);
            if (TOOLS[i] == current)  SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            else if (i == hover)      SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
            else                      continue;
            SDL_RenderFillRect(r, &b);
        }
        for (int i = 0; i < COUNT; ++i) {
            SDL_Rect b = button(i);
            int ox = b.x + (BTN - ICON * ICON_SCALE) / 2, oy = b.y + (BTN - ICON * ICON_SCALE) / 2;
            for (int y = 0; y < ICON; ++y)
                for (int x = 0; x < ICON; ++x) {
                    SDL_Color c;
                    switch (ICONS[i][y][x]) {
                    case '#': c = {235, 235, 240, 255}; break;
                    case 'h': c = {176, 124,  76, 255}; break;
                    case 'c': c = {brush.r, brush.g, brush.b, 255}; break;
                    case 'w': c = {120, 140, 200, 255}; break;
                    case 'p': c = {236, 130, 150, 255}; break;
                    case 't': c = TILE_PICK_COLOR; break;
                    case 'g': c = { 96,  96, 112, 255}; break;
                    default: continue;
                    }
                    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
                    SDL_Rect px{ox + x * ICON_SCALE, oy + y * ICON_SCALE, ICON_SCALE, ICON_SCALE};
                    SDL_RenderFillRect(r, &px);
                }
        }
    }
};

// Top-left HUD (right of the toolbox): zoom level and the current brush color, or with the
// TileEdit tool the picked tile (`pickSrc` is its tileset, nullptr when no tile is picked).
static void drawHud(SDL_Renderer* r, int zoom, SDL_Color brush, bool tileTool,
                    const Tileset* pickSrc, int pickIndex) {
    char label[32];
    if (!tileTool)    std::snprintf(label, sizeof label, "ZOOM %dx", zoom);
    else if (pickSrc) std::snprintf(label, sizeof label, "ZOOM %dx  TILE %d", zoom, pickIndex);
    else              std::snprintf(label, sizeof label, "ZOOM %dx  PICK A TILE", zoom);
    const int pad = 6, margin = 10, textH = 7 * FONT_SCALE;
    int textW = textWidth(label, FONT_SCALE);
    int swatch = textH;
    SDL_Rect bg{Toolbox::W + margin, margin, textW + 3 * pad + swatch, textH + 2 * pad};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    drawText(r, label, bg.x + pad, margin + pad, FONT_SCALE);

    SDL_Rect sw{bg.x + 2 * pad + textW, margin + pad, swatch, swatch};
    if (!tileTool) {
        SDL_SetRenderDrawColor(r, brush.r, brush.g, brush.b, 255);
        SDL_RenderFillRect(r, &sw);
    } else if (pickSrc) {
        SDL_Rect src = pickSrc->tileRect(pickIndex);
        SDL_SetRenderDrawColor(r, 64, 64, 72, 255);  // behind transparent pixels
        SDL_RenderFillRect(r, &sw);
        SDL_RenderCopy(r, pickSrc->tex, &src, &sw);
    }
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    SDL_RenderDrawRect(r, &sw);
}

// Right-click context menu.
struct ContextMenu {
    static constexpr int PAD = 8, ITEM_H = 7 * FONT_SCALE + 2 * PAD;
    static constexpr const char* ITEMS[] = {"Add Tileset", "Add TileMap"};
    static constexpr int COUNT = (int)(sizeof ITEMS / sizeof ITEMS[0]);

    bool open = false;
    int x = 0, y = 0;    // screen position of the top-left corner
    int wx = 0, wy = 0;  // world point that was right-clicked
    int hover = -1;

    int width() const {
        int w = 0;
        for (const char* s : ITEMS) w = SDL_max(w, textWidth(s, FONT_SCALE));
        return w + 2 * PAD + 40;
    }

    void show(int sx, int sy, int worldX, int worldY, int sw, int sh) {
        open = true;
        wx = worldX; wy = worldY;
        x = SDL_min(sx, sw - width());   // keep it on screen
        y = SDL_min(sy, sh - COUNT * ITEM_H);
        hover = -1;
    }

    int itemAt(int sx, int sy) const {
        if (sx < x || sx >= x + width() || sy < y) return -1;
        int i = (sy - y) / ITEM_H;
        return i < COUNT ? i : -1;
    }

    void draw(SDL_Renderer* r) const {
        SDL_Rect box{x, y, width(), COUNT * ITEM_H};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 90);  // drop shadow
        SDL_Rect shadow{box.x + 3, box.y + 3, box.w, box.h};
        SDL_RenderFillRect(r, &shadow);
        SDL_SetRenderDrawColor(r, 44, 44, 52, 255);
        SDL_RenderFillRect(r, &box);
        for (int i = 0; i < COUNT; ++i) {
            if (i == hover) {
                SDL_Rect hl{x + 1, y + i * ITEM_H + 1, box.w - 2, ITEM_H - 2};
                SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
                SDL_RenderFillRect(r, &hl);
            }
            SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
            drawText(r, ITEMS[i], x + PAD, y + i * ITEM_H + PAD, FONT_SCALE);
        }
        SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
        SDL_RenderDrawRect(r, &box);
    }
};

// Shared look of the modal dialogs: dims the screen, then draws the box and its title bar.
static void drawDialogFrame(SDL_Renderer* r, int sw, int sh, const SDL_Rect& box,
                            const SDL_Rect& title, const char* caption) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 120);  // dim everything behind the dialog
    SDL_Rect screen{0, 0, sw, sh};
    SDL_RenderFillRect(r, &screen);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 90);
    SDL_Rect shadow{box.x + 4, box.y + 4, box.w, box.h};
    SDL_RenderFillRect(r, &shadow);
    SDL_SetRenderDrawColor(r, 44, 44, 52, 255);
    SDL_RenderFillRect(r, &box);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
    SDL_RenderDrawRect(r, &box);
    SDL_SetRenderDrawColor(r, FRAME_COLOR.r, FRAME_COLOR.g, FRAME_COLOR.b, 255);
    SDL_RenderFillRect(r, &title);
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, caption, title.x + 8, title.y + (TITLE_H - 7 * FONT_SCALE) / 2, FONT_SCALE);
}

// Dialog button. `primary` is the blue default action; a disabled button is greyed out.
static void drawButton(SDL_Renderer* r, const SDL_Rect& rc, const char* label,
                       bool primary, bool enabled, bool hot) {
    if (!enabled)     SDL_SetRenderDrawColor(r, 64, 64, 72, 255);
    else if (primary) SDL_SetRenderDrawColor(r, hot ? 84 : 58, hot ? 130 : 96, hot ? 214 : 168, 255);
    else              SDL_SetRenderDrawColor(r, hot ? 82 : 62, hot ? 82 : 62, hot ? 94 : 72, 255);
    SDL_RenderFillRect(r, &rc);
    if (enabled) SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    else         SDL_SetRenderDrawColor(r, 130, 130, 138, 255);
    drawText(r, label, rc.x + (rc.w - textWidth(label, FONT_SCALE)) / 2,
             rc.y + (rc.h - 7 * FONT_SCALE) / 2, FONT_SCALE);
}

// Modal "New Tileset" dialog: asks for the tile size and the tileset size in tiles.
struct NewTilesetDialog {
    enum class Action { None, Create, Cancel };
    enum Button { NO_BUTTON = -1, CREATE = 0, CANCEL = 1 };
    static constexpr int FIELDS = 3;  // 0: tile size (px), 1: width (tiles), 2: height (tiles)
    static constexpr const char* LABELS[FIELDS] = {"Tile size", "Width", "Height"};
    static constexpr const char* UNITS[FIELDS]  = {"px", "tiles", "tiles"};
    static constexpr int MAX_VAL[FIELDS] = {MAX_TILE_SIZE, MAX_TILES, MAX_TILES};
    static constexpr int MAX_DIGITS = 3;
    // Layout, in screen pixels.
    static constexpr int W = 400, PAD = 16, ROW = 40, LABEL_W = 154;
    static constexpr int FIELD_W = 88, FIELD_H = 30, INFO_H = 24, BTN_W = 104, BTN_H = 32;

    bool open = false;
    int wx = 0, wy = 0;  // world point where the new tileset's top-left corner goes
    char text[FIELDS][MAX_DIGITS + 1] = {"16", "8", "8"};  // kept between openings
    int focus = 0;
    bool replace = true;  // focused text is selected: the next digit typed replaces it
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, field[FIELDS], info, button[2]; };

    static Layout layout(int sw, int sh) {
        const int h = TITLE_H + PAD + FIELDS * ROW + INFO_H + PAD + BTN_H + PAD;
        Layout l;
        l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
        l.title = {l.box.x, l.box.y, W, TITLE_H};
        int y = l.box.y + TITLE_H + PAD;
        for (int i = 0; i < FIELDS; ++i)
            l.field[i] = {l.box.x + PAD + LABEL_W, y + i * ROW, FIELD_W, FIELD_H};
        l.info = {l.box.x + PAD, y + FIELDS * ROW, W - 2 * PAD, INFO_H};
        int by = l.box.y + h - PAD - BTN_H;
        l.button[CANCEL] = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
        l.button[CREATE] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
        return l;
    }

    void show(int worldX, int worldY) {
        open = true;
        wx = worldX; wy = worldY;
        focus = 0; replace = true; hover = NO_BUTTON;
        SDL_StartTextInput();  // typed characters arrive as SDL_TEXTINPUT, whatever the layout
    }

    void close() {
        open = false;
        SDL_StopTextInput();
    }

    int value(int i) const { return SDL_atoi(text[i]); }

    // Writes the resulting size, or what is wrong, into `msg`; returns whether it can be created.
    bool check(char* msg, size_t n) const {
        for (int i = 0; i < FIELDS; ++i)
            if (value(i) < 1 || value(i) > MAX_VAL[i]) {
                std::snprintf(msg, n, "%s must be 1-%d", LABELS[i], MAX_VAL[i]);
                return false;
            }
        int pw = value(0) * value(1), ph = value(0) * value(2);
        if (pw > MAX_TILESET_PX || ph > MAX_TILESET_PX) {
            std::snprintf(msg, n, "%d x %d px - max %d", pw, ph, MAX_TILESET_PX);
            return false;
        }
        std::snprintf(msg, n, "Result %d x %d px", pw, ph);
        return true;
    }
    bool valid() const { char msg[64]; return check(msg, sizeof msg); }

    void focusField(int i) { focus = (i + FIELDS) % FIELDS; replace = true; }

    void onText(const char* s) {
        for (; *s; ++s) {
            if (*s < '0' || *s > '9') continue;
            if (replace) { text[focus][0] = '\0'; replace = false; }
            size_t len = SDL_strlen(text[focus]);
            if (len < MAX_DIGITS) { text[focus][len] = *s; text[focus][len + 1] = '\0'; }
        }
    }

    Action onKey(SDL_Keycode key, Uint16 mod) {
        switch (key) {
        case SDLK_ESCAPE: return Action::Cancel;
        case SDLK_RETURN: case SDLK_KP_ENTER: return valid() ? Action::Create : Action::None;
        case SDLK_TAB:    focusField(focus + ((mod & KMOD_SHIFT) ? -1 : 1)); break;
        case SDLK_BACKSPACE: {
            size_t len = SDL_strlen(text[focus]);
            if (replace) text[focus][0] = '\0';
            else if (len > 0) text[focus][len - 1] = '\0';
            replace = false;
            break;
        }
        case SDLK_UP: case SDLK_DOWN: {
            int v = SDL_clamp(value(focus) + (key == SDLK_UP ? 1 : -1), 1, MAX_VAL[focus]);
            std::snprintf(text[focus], sizeof text[focus], "%d", v);
            replace = true;
            break;
        }
        default: break;
        }
        return Action::None;
    }

    int buttonAt(int sx, int sy, int sw, int sh) const {
        Layout l = layout(sw, sh);
        SDL_Point p{sx, sy};
        for (int b : {CREATE, CANCEL})
            if (SDL_PointInRect(&p, &l.button[b])) return b;
        return NO_BUTTON;
    }

    Action onClick(int sx, int sy, int sw, int sh) {
        Layout l = layout(sw, sh);
        SDL_Point p{sx, sy};
        for (int i = 0; i < FIELDS; ++i) {
            // The label and unit next to a field are clickable too.
            SDL_Rect row{l.box.x, l.field[i].y, l.box.w, l.field[i].h};
            if (SDL_PointInRect(&p, &row)) { focusField(i); return Action::None; }
        }
        switch (buttonAt(sx, sy, sw, sh)) {
        case CREATE: return valid() ? Action::Create : Action::None;
        case CANCEL: return Action::Cancel;
        default:     return Action::None;  // clicks elsewhere are ignored: the dialog is modal
        }
    }

    void draw(SDL_Renderer* r, int sw, int sh) const {
        const Layout l = layout(sw, sh);
        const int textH = 7 * FONT_SCALE, charW = 6 * FONT_SCALE;
        drawDialogFrame(r, sw, sh, l.box, l.title, "New Tileset");

        bool caretOn = (SDL_GetTicks() / 500) % 2 == 0;
        for (int i = 0; i < FIELDS; ++i) {
            const SDL_Rect& f = l.field[i];
            int ty = f.y + (f.h - textH) / 2;
            SDL_SetRenderDrawColor(r, 200, 200, 208, 255);
            drawText(r, LABELS[i], l.box.x + PAD, ty, FONT_SCALE);
            drawText(r, UNITS[i], f.x + f.w + 10, ty, FONT_SCALE);

            SDL_SetRenderDrawColor(r, 24, 24, 30, 255);
            SDL_RenderFillRect(r, &f);
            bool focused = i == focus;
            int len = (int)SDL_strlen(text[i]);
            if (focused && replace && len > 0) {  // selection highlight
                SDL_Rect sel{f.x + 6, ty - 3, len * charW + 2, textH + 6};
                SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
                SDL_RenderFillRect(r, &sel);
            }
            SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
            drawText(r, text[i], f.x + 8, ty, FONT_SCALE);
            if (focused && !replace && caretOn) {
                SDL_Rect caret{f.x + 8 + len * charW, ty - 2, 2, textH + 4};
                SDL_RenderFillRect(r, &caret);
            }
            SDL_Color b = focused ? FRAME_COLOR_ACTIVE : SDL_Color{90, 90, 100, 255};
            SDL_SetRenderDrawColor(r, b.r, b.g, b.b, 255);
            SDL_RenderDrawRect(r, &f);
            if (focused) {  // 2px border on the focused field
                SDL_Rect inner{f.x + 1, f.y + 1, f.w - 2, f.h - 2};
                SDL_RenderDrawRect(r, &inner);
            }
        }

        char msg[64];
        bool ok = check(msg, sizeof msg);
        if (ok) SDL_SetRenderDrawColor(r, 160, 160, 170, 255);
        else    SDL_SetRenderDrawColor(r, 235, 100, 100, 255);
        drawText(r, msg, l.info.x, l.info.y + (l.info.h - textH) / 2, FONT_SCALE);

        drawButton(r, l.button[CREATE], "Create", true, ok, hover == CREATE);
        drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
    }
};

// Modal "New TileMap" dialog: pick the existing tileset whose tiles the new tilemap will use.
struct NewTileMapDialog {
    enum class Action { None, Create, Cancel };
    enum Button { NO_BUTTON = -1, CREATE = 0, CANCEL = 1 };
    struct Entry { int id, tile, cols, rows; };
    // Layout, in screen pixels.
    static constexpr int W = 400, PAD = 16, LABEL_H = 28, ROW_H = 30, VISIBLE = 8, SCROLLBAR_W = 6;
    static constexpr int BTN_W = 104, BTN_H = 32;

    bool open = false;
    int wx = 0, wy = 0;          // world point where the new tilemap's top-left corner goes
    std::vector<Entry> entries;  // the tilesets, by id; taken when shown (the dialog is modal)
    int selected = -1;           // index into entries, -1 when there are none
    int scroll = 0;              // first visible entry
    int lastId = 0;              // tileset picked last time: preselected on the next opening
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, label, list, button[2]; };

    static Layout layout(int sw, int sh) {
        const int h = TITLE_H + PAD + LABEL_H + VISIBLE * ROW_H + PAD + BTN_H + PAD;
        Layout l;
        l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
        l.title = {l.box.x, l.box.y, W, TITLE_H};
        l.label = {l.box.x + PAD, l.box.y + TITLE_H + PAD, W - 2 * PAD, LABEL_H};
        l.list  = {l.label.x, l.label.y + LABEL_H, W - 2 * PAD, VISIBLE * ROW_H};
        int by = l.box.y + h - PAD - BTN_H;
        l.button[CANCEL] = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
        l.button[CREATE] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
        return l;
    }

    void show(int worldX, int worldY, const std::vector<Tileset>& sets) {
        open = true;
        wx = worldX; wy = worldY;
        hover = NO_BUTTON;
        entries.clear();
        for (const Tileset& t : sets)
            if (t.paintable()) entries.push_back({t.id, t.tile, t.w / t.tile, t.h / t.tile});
        std::sort(entries.begin(), entries.end(),
                  [](const Entry& a, const Entry& b) { return a.id < b.id; });
        // Preselect the tileset picked last time, otherwise the newest one.
        selected = (int)entries.size() - 1;
        for (int i = 0; i < (int)entries.size(); ++i)
            if (entries[i].id == lastId) selected = i;
        scroll = 0;
        reveal();
    }

    void close() { open = false; }

    const Entry& chosen() const { return entries[selected]; }  // valid after Action::Create

    void reveal() {  // scroll so the selected entry is visible
        if (selected < 0) return;
        if (selected < scroll) scroll = selected;
        else if (selected >= scroll + VISIBLE) scroll = selected - VISIBLE + 1;
    }

    void select(int i) {
        if (entries.empty()) return;
        selected = SDL_clamp(i, 0, (int)entries.size() - 1);
        reveal();
    }

    void scrollBy(int rows) {
        scroll = SDL_clamp(scroll + rows, 0, SDL_max(0, (int)entries.size() - VISIBLE));
    }

    Action confirm() {
        if (selected < 0) return Action::None;
        lastId = entries[selected].id;
        return Action::Create;
    }

    Action onKey(SDL_Keycode key) {
        switch (key) {
        case SDLK_ESCAPE:   return Action::Cancel;
        case SDLK_RETURN: case SDLK_KP_ENTER: return confirm();
        case SDLK_UP:       select(selected - 1); break;
        case SDLK_DOWN:     select(selected + 1); break;
        case SDLK_PAGEUP:   select(selected - VISIBLE); break;
        case SDLK_PAGEDOWN: select(selected + VISIBLE); break;
        case SDLK_HOME:     select(0); break;
        case SDLK_END:      select((int)entries.size() - 1); break;
        default: break;
        }
        return Action::None;
    }

    int rowAt(int sx, int sy, int sw, int sh) const {
        Layout l = layout(sw, sh);
        SDL_Point p{sx, sy};
        if (!SDL_PointInRect(&p, &l.list)) return -1;
        int i = scroll + (sy - l.list.y) / ROW_H;
        return i < (int)entries.size() ? i : -1;
    }

    int buttonAt(int sx, int sy, int sw, int sh) const {
        Layout l = layout(sw, sh);
        SDL_Point p{sx, sy};
        for (int b : {CREATE, CANCEL})
            if (SDL_PointInRect(&p, &l.button[b])) return b;
        return NO_BUTTON;
    }

    // `clicks` is SDL's click count: a double-click on an entry creates the tilemap.
    Action onClick(int sx, int sy, int sw, int sh, int clicks) {
        int row = rowAt(sx, sy, sw, sh);
        if (row >= 0) {
            select(row);
            return clicks >= 2 ? confirm() : Action::None;
        }
        switch (buttonAt(sx, sy, sw, sh)) {
        case CREATE: return confirm();
        case CANCEL: return Action::Cancel;
        default:     return Action::None;  // clicks elsewhere are ignored: the dialog is modal
        }
    }

    void draw(SDL_Renderer* r, int sw, int sh) const {
        const Layout l = layout(sw, sh);
        const int textH = 7 * FONT_SCALE;
        drawDialogFrame(r, sw, sh, l.box, l.title, "New TileMap");

        SDL_SetRenderDrawColor(r, 200, 200, 208, 255);
        drawText(r, "Tileset to use", l.label.x, l.label.y + (LABEL_H - 8 - textH) / 2, FONT_SCALE);

        SDL_SetRenderDrawColor(r, 24, 24, 30, 255);
        SDL_RenderFillRect(r, &l.list);
        const int n = (int)entries.size();
        if (n == 0) {
            const char* msg = "No tilesets - add one first";
            SDL_SetRenderDrawColor(r, 235, 100, 100, 255);
            drawText(r, msg, l.list.x + (l.list.w - textWidth(msg, FONT_SCALE)) / 2,
                     l.list.y + (l.list.h - textH) / 2, FONT_SCALE);
        }
        const bool scrollbar = n > VISIBLE;
        const int rowW = l.list.w - (scrollbar ? SCROLLBAR_W + 2 : 0);
        for (int i = scroll; i < SDL_min(n, scroll + VISIBLE); ++i) {
            SDL_Rect row{l.list.x, l.list.y + (i - scroll) * ROW_H, rowW, ROW_H};
            if (i == selected) {
                SDL_Rect hl{row.x + 1, row.y + 1, row.w - 2, row.h - 2};
                SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
                SDL_RenderFillRect(r, &hl);
            }
            const Entry& e = entries[i];
            char name[24], info[32];
            std::snprintf(name, sizeof name, "Tileset %d", e.id);
            std::snprintf(info, sizeof info, "%dpx  %dx%d", e.tile, e.cols, e.rows);
            int ty = row.y + (ROW_H - textH) / 2;
            SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
            drawText(r, name, row.x + 8, ty, FONT_SCALE);
            if (i == selected) SDL_SetRenderDrawColor(r, 215, 225, 245, 255);
            else               SDL_SetRenderDrawColor(r, 150, 150, 160, 255);
            drawText(r, info, row.x + row.w - 8 - textWidth(info, FONT_SCALE), ty, FONT_SCALE);
        }
        if (scrollbar) {
            SDL_Rect thumb{l.list.x + l.list.w - SCROLLBAR_W - 1, l.list.y + l.list.h * scroll / n,
                           SCROLLBAR_W, SDL_max(8, l.list.h * VISIBLE / n)};
            SDL_SetRenderDrawColor(r, 110, 110, 122, 255);
            SDL_RenderFillRect(r, &thumb);
        }
        SDL_SetRenderDrawColor(r, 90, 90, 100, 255);
        SDL_RenderDrawRect(r, &l.list);

        drawButton(r, l.button[CREATE], "Create", true, selected >= 0, hover == CREATE);
        drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
    }
};

int main(int, char**) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("SpriteEditor",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!renderer) {
        std::fprintf(stderr, "SDL setup failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Cursor* arrowCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    SDL_Cursor* panCursor   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEALL);
    SDL_Cursor* brushCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    SDL_Cursor* grabCursor  = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    SDL_Cursor* noCursor    = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NO);
    SDL_Cursor* curCursor   = arrowCursor;

    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    Camera cam;
    cam.reset(w, h);

    std::vector<Tileset> tilesets;  // tilesets and tilemaps, back to front: the last is on top
    int nextTilesetId = 1;
    int nextTileMapId = 1;
    ContextMenu menu;
    NewTilesetDialog dialog;
    NewTileMapDialog mapDialog;
    SDL_StopTextInput();  // SDL starts with text input on; only the dialog needs it
    SDL_Color brushColor = PALETTE[1];
    Tool tool = Tool::Brush;
    auto paintColor = [&] { return tool == Tool::Eraser ? ERASE_COLOR : brushColor; };
    int pickTileset = 0;   // TileEdit: id of the tileset the picked tile is from, 0 if none picked
    int pickTile = -1;     // and the tile's index in it
    // TileEdit paints only on tilemaps that use the tileset the picked tile comes from.
    auto canPlaceOn = [&](const Tileset& t) {
        return !t.paintable() && pickTile >= 0 && t.tilesetId == pickTileset;
    };

    bool running = true;
    bool spaceHeld = false;
    Uint8 panButton = 0;           // mouse button currently panning, 0 if none
    bool rightDown = false;        // right button held but not (yet) panning
    int rightStartX = 0, rightStartY = 0;
    int paintTarget = -1;          // tileset being painted, -1 if not painting
    int lastPx = 0, lastPy = 0;    // last painted world pixel
    int dragTarget = -1;           // tileset being moved by its title bar, -1 if none
    int dragTileX = 0, dragTileY = 0;    // its world position when the drag (re)started
    int dragMouseX = 0, dragMouseY = 0;  // mouse screen position at that moment
    float wheelAccum = 0;          // collects fractional (touchpad) scrolling until a full step
    Uint64 last = SDL_GetPerformanceCounter();

    // Switching tools ends the current stroke, so it never continues with another tool.
    auto setTool = [&](Tool t) { tool = t; paintTarget = -1; };

    // World pixel under a screen point.
    auto worldPixel = [&](int sx, int sy, int& px, int& py) {
        px = (int)std::floor(cam.toWorldX((float)sx));
        py = (int)std::floor(cam.toWorldY((float)sy));
    };

    // Start (or restart, after a zoom) a title-bar drag from the current mouse position.
    auto anchorDrag = [&](int sx, int sy) {
        dragTileX = tilesets[dragTarget].x;
        dragTileY = tilesets[dragTarget].y;
        dragMouseX = sx; dragMouseY = sy;
    };

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (dialog.open) {
                // The dialog is modal: it takes keyboard and mouse input. Quit, window events and
                // key/button releases still go through below so no key or button stays "held".
                using Action = NewTilesetDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:     act = dialog.onKey(e.key.keysym.sym, e.key.keysym.mod); break;
                case SDL_TEXTINPUT:   dialog.onText(e.text.text); break;
                case SDL_MOUSEMOTION: dialog.hover = dialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:  break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = dialog.onClick(e.button.x, e.button.y, w, h);
                    break;
                default: consumed = false; break;
                }
                if (act == Action::Create) {
                    if (createTileset(renderer, tilesets, nextTilesetId, dialog.wx, dialog.wy,
                                      dialog.value(0), dialog.value(1), dialog.value(2)))
                        ++nextTilesetId;
                    dialog.close();
                } else if (act == Action::Cancel) {
                    dialog.close();
                }
                if (consumed) continue;
            }

            if (mapDialog.open) {  // modal too, same rules as above
                using Action = NewTileMapDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:     act = mapDialog.onKey(e.key.keysym.sym); break;
                case SDL_MOUSEMOTION: mapDialog.hover = mapDialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:
                    mapDialog.scrollBy(e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? e.wheel.y : -e.wheel.y);
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = mapDialog.onClick(e.button.x, e.button.y, w, h, e.button.clicks);
                    break;
                default: consumed = false; break;
                }
                if (act == Action::Create) {
                    const NewTileMapDialog::Entry& ts = mapDialog.chosen();
                    createTileMap(tilesets, nextTileMapId++, mapDialog.wx, mapDialog.wy, ts.id, ts.tile);
                    mapDialog.close();
                } else if (act == Action::Cancel) {
                    mapDialog.close();
                }
                if (consumed) continue;
            }

            switch (e.type) {
            case SDL_QUIT:
                running = false;
                break;

            case SDL_WINDOWEVENT:
                // Keep the view centered on the same spot when the window resizes.
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    int nw, nh;
                    SDL_GetRendererOutputSize(renderer, &nw, &nh);
                    cam.x += (w - nw) / 2.0f / cam.zoom;
                    cam.y += (h - nh) / 2.0f / cam.zoom;
                    w = nw; h = nh;
                    menu.open = false;
                }
                break;

            case SDL_MOUSEBUTTONDOWN: {
                const int mx = e.button.x, my = e.button.y;
                if (menu.open) {
                    // Any click while the menu is open is consumed: run the item or dismiss.
                    if (e.button.button == SDL_BUTTON_LEFT) {
                        // New windows get their corner snapped to the grid under the click.
                        int item = menu.itemAt(mx, my);
                        int gx = (int)(std::floor(menu.wx / GRID_STEP) * GRID_STEP);
                        int gy = (int)(std::floor(menu.wy / GRID_STEP) * GRID_STEP);
                        if (item == 0)
                            dialog.show(gx, gy);  // asks for the size; the dialog creates it
                        else if (item == 1)
                            mapDialog.show(gx, gy, tilesets);  // asks for the tileset to use
                        menu.open = false;
                        break;
                    }
                    menu.open = false;  // other buttons dismiss and carry on as usual
                }
                if (panButton) break;

                if (Toolbox::contains(mx)) {  // the toolbox takes every click over it
                    int b = Toolbox::buttonAt(mx, my);
                    if (e.button.button == SDL_BUTTON_LEFT && b >= 0) setTool(Toolbox::TOOLS[b]);
                    break;
                }

                if (e.button.button == SDL_BUTTON_MIDDLE ||
                    (e.button.button == SDL_BUTTON_LEFT && spaceHeld)) {
                    panButton = e.button.button;
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    rightDown = true;  // becomes a pan once it moves, otherwise opens the menu
                    rightStartX = mx; rightStartY = my;
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    Hit hit = hitTest(tilesets, cam, mx, my);
                    if (hit.index < 0) break;
                    // Clicking anywhere on a window brings it to the front.
                    std::rotate(tilesets.begin() + hit.index, tilesets.begin() + hit.index + 1,
                                tilesets.end());
                    int top = (int)tilesets.size() - 1;
                    if (hit.part == Part::Title) {
                        dragTarget = top;
                        anchorDrag(mx, my);
                    } else if (hit.part == Part::Body) {
                        Tileset& t = tilesets[top];
                        int px, py;
                        worldPixel(mx, my, px, py);
                        if (tool == Tool::TileEdit) {
                            if (t.paintable()) {  // pick the tile under the mouse
                                int index = t.tileIndexAt(px, py);
                                if (index >= 0) { pickTileset = t.id; pickTile = index; }
                            } else if (canPlaceOn(t)) {
                                paintTarget = top;
                                t.lineCells(px, py, px, py, pickTile);
                                lastPx = px; lastPy = py;
                            }
                        } else if (t.paintable()) {
                            paintTarget = top;
                            t.set(px, py, paintColor());
                            lastPx = px; lastPy = py;
                        }
                    }
                }
                break;
            }

            case SDL_MOUSEBUTTONUP:
                if (e.button.button == panButton) {
                    panButton = 0;
                    rightDown = false;
                } else if (e.button.button == SDL_BUTTON_RIGHT && rightDown) {
                    rightDown = false;
                    int px, py;
                    worldPixel(e.button.x, e.button.y, px, py);
                    menu.show(e.button.x, e.button.y, px, py, w, h);
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    paintTarget = -1;
                    dragTarget = -1;
                }
                break;

            case SDL_MOUSEMOTION:
                if (rightDown && !panButton && paintTarget < 0 && dragTarget < 0 &&
                    (std::abs(e.motion.x - rightStartX) > DRAG_THRESHOLD ||
                     std::abs(e.motion.y - rightStartY) > DRAG_THRESHOLD)) {
                    panButton = SDL_BUTTON_RIGHT;
                    // Catch up on the movement made before the threshold was crossed.
                    cam.x -= (e.motion.x - rightStartX - e.motion.xrel) / (float)cam.zoom;
                    cam.y -= (e.motion.y - rightStartY - e.motion.yrel) / (float)cam.zoom;
                }
                if (panButton) {
                    cam.x -= e.motion.xrel / (float)cam.zoom;
                    cam.y -= e.motion.yrel / (float)cam.zoom;
                } else if (dragTarget >= 0) {
                    // Follow the mouse, snapping the corner to the grid so tiles stay aligned.
                    float nx = dragTileX + (e.motion.x - dragMouseX) / (float)cam.zoom;
                    float ny = dragTileY + (e.motion.y - dragMouseY) / (float)cam.zoom;
                    tilesets[dragTarget].x = (int)(std::round(nx / GRID_STEP) * GRID_STEP);
                    tilesets[dragTarget].y = (int)(std::round(ny / GRID_STEP) * GRID_STEP);
                } else if (paintTarget >= 0) {
                    int px, py;
                    worldPixel(e.motion.x, e.motion.y, px, py);
                    Tileset& t = tilesets[paintTarget];
                    if (t.paintable()) t.line(lastPx, lastPy, px, py, paintColor());
                    else               t.lineCells(lastPx, lastPy, px, py, pickTile);
                    lastPx = px; lastPy = py;
                }
                if (menu.open) menu.hover = menu.itemAt(e.motion.x, e.motion.y);
                break;

            case SDL_MOUSEWHEEL: {
                int mx, my;
                SDL_GetMouseState(&mx, &my);
                float notches = e.wheel.preciseY;
                if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) notches = -notches;
                wheelAccum += notches;
                int steps = (int)wheelAccum;  // truncates toward zero
                if (steps != 0) {
                    wheelAccum -= steps;
                    menu.open = false;
                    cam.zoomAt((float)mx, (float)my, steps);
                    if (paintTarget >= 0) worldPixel(mx, my, lastPx, lastPy);  // no stray line
                    if (dragTarget >= 0) anchorDrag(mx, my);  // old anchor was at the old zoom
                }
                break;
            }

            case SDL_KEYDOWN:
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE:
                    if (menu.open) menu.open = false;
                    else running = false;
                    break;
                case SDLK_SPACE:  spaceHeld = true; break;
                case SDLK_b:      setTool(Tool::Brush); break;
                case SDLK_e:      setTool(Tool::Eraser); break;
                case SDLK_t:      setTool(Tool::TileEdit); break;
                case SDLK_HOME:   cam.reset(w, h); break;
                case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, +1); break;
                case SDLK_MINUS: case SDLK_KP_MINUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, -1); break;
                case SDLK_F11: {
                    bool fs = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    break;
                }
                default:
                    if (e.key.keysym.sym >= SDLK_1 && e.key.keysym.sym <= SDLK_8)
                        brushColor = PALETTE[e.key.keysym.sym - SDLK_1];
                    break;
                }
                break;

            case SDL_KEYUP:
                if (e.key.keysym.sym == SDLK_SPACE) spaceHeld = false;
                break;
            }
        }

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;

        // Arrow-key panning (screen-space speed, so it feels the same at any zoom).
        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        const bool modal = dialog.open || mapDialog.open;
        float pan = modal ? 0 : KEY_PAN_SPEED * dt / cam.zoom;  // Up/Down belong to the dialog
        if (keys[SDL_SCANCODE_LEFT])  cam.x -= pan;
        if (keys[SDL_SCANCODE_RIGHT]) cam.x += pan;
        if (keys[SDL_SCANCODE_UP])    cam.y -= pan;
        if (keys[SDL_SCANCODE_DOWN])  cam.y += pan;

        // What is under the mouse decides the cursor and the brush preview.
        int mx, my, hoverPx, hoverPy;
        SDL_GetMouseState(&mx, &my);
        worldPixel(mx, my, hoverPx, hoverPy);
        bool idle = !menu.open && !modal && !panButton && !spaceHeld &&
                    dragTarget < 0 && paintTarget < 0;
        bool overToolbox = Toolbox::contains(mx);
        Hit hover = idle && !overToolbox ? hitTest(tilesets, cam, mx, my) : Hit{};
        // The window whose canvas the tool would act on: the one being painted, or the one under
        // an idle mouse.
        int aimIndex = paintTarget >= 0 ? paintTarget : hover.part == Part::Body ? hover.index : -1;
        const Tileset* aim = aimIndex >= 0 && !overToolbox &&
                             tilesets[aimIndex].contains(hoverPx, hoverPy) ? &tilesets[aimIndex] : nullptr;
        const bool tileTool = tool == Tool::TileEdit;
        bool overTileset = aim && aim->paintable() && !tileTool;  // brush / eraser on pixels
        bool pickingTile = aim && aim->paintable() && tileTool;   // TileEdit over a tileset
        bool placingTile = aim && tileTool && canPlaceOn(*aim);   // TileEdit over a matching tilemap
        bool tileBlocked = aim && tileTool && !aim->paintable() && !placingTile;
        SDL_Cursor* want = (panButton || spaceHeld || dragTarget >= 0) ? panCursor
                         : hover.part == Part::Title ? grabCursor
                         : tileBlocked ? noCursor
                         : overTileset || pickingTile || placingTile ? brushCursor : arrowCursor;
        if (want != curCursor) { SDL_SetCursor(want); curCursor = want; }
        int activeFrame = dragTarget >= 0 ? dragTarget
                        : hover.part == Part::Title ? hover.index : -1;

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
        SDL_RenderClear(renderer);
        drawGrid(renderer, cam, w, h);
        // Upload painted pixels first: tilemaps draw from these textures, maybe before the tileset.
        for (Tileset& t : tilesets)
            if (t.paintable() && t.dirty) {
                SDL_UpdateTexture(t.tex, nullptr, t.pixels.data(), t.w * (int)sizeof(SDL_Color));
                t.dirty = false;
            }
        // Outline a whole tile of window `t` with a `thick`-pixel border.
        auto outlineTile = [&](const Tileset& t, int col, int row, SDL_Color c, int thick) {
            SDL_Rect rc = worldRect(cam, t.x + col * t.tile, t.y + row * t.tile, t.tile, t.tile);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
            for (int k = 0; k < thick && rc.w > 2 * k && rc.h > 2 * k; ++k) {
                SDL_Rect ring{rc.x + k, rc.y + k, rc.w - 2 * k, rc.h - 2 * k};
                SDL_RenderDrawRect(renderer, &ring);
            }
        };
        const Tileset* pickSrc = pickTile >= 0 ? findTileset(tilesets, pickTileset) : nullptr;
        for (int i = 0; i < (int)tilesets.size(); ++i) {
            const Tileset& t = tilesets[i];
            const Tileset* source = t.paintable() ? nullptr : findTileset(tilesets, t.tilesetId);
            drawTileset(renderer, cam, t, source, w, h, i == activeFrame);
            // With TileEdit, mark the picked tile in its tileset (drawn here so windows on top
            // still cover it).
            if (tileTool && &t == pickSrc)
                outlineTile(t, pickTile % t.cols(), pickTile / t.cols(), TILE_PICK_COLOR, 2);
        }

        if (pickingTile) {  // the tile a click would pick
            int col, row;
            aim->cellAt(hoverPx, hoverPy, col, row);
            outlineTile(*aim, col, row, SDL_Color{255, 255, 255, 200}, 1);
        }
        if (placingTile && pickSrc) {  // ghost of the picked tile in the cell a click would set
            int col, row;
            aim->cellAt(hoverPx, hoverPy, col, row);
            SDL_Rect src = pickSrc->tileRect(pickTile);
            SDL_Rect cell = worldRect(cam, aim->x + col * aim->tile, aim->y + row * aim->tile,
                                      aim->tile, aim->tile);
            SDL_SetTextureAlphaMod(pickSrc->tex, 170);
            SDL_RenderCopy(renderer, pickSrc->tex, &src, &cell);
            SDL_SetTextureAlphaMod(pickSrc->tex, 255);
            outlineTile(*aim, col, row, TILE_PICK_COLOR, 1);
        }

        if (overTileset) {  // outline the pixel the tool would paint (white for the eraser)
            SDL_Rect px = worldRect(cam, hoverPx, hoverPy, 1, 1);
            SDL_Color c = tool == Tool::Eraser ? SDL_Color{255, 255, 255, 255} : brushColor;
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, 200);
            if (cam.zoom >= 3) SDL_RenderDrawRect(renderer, &px);
            else               SDL_RenderFillRect(renderer, &px);
        }

        int toolHover = !menu.open && !modal ? Toolbox::buttonAt(mx, my) : -1;
        Toolbox::draw(renderer, h, tool, toolHover, brushColor);
        drawHud(renderer, cam.zoom, brushColor, tileTool, pickSrc, pickTile);
        if (menu.open) menu.draw(renderer);
        if (dialog.open) dialog.draw(renderer, w, h);
        if (mapDialog.open) mapDialog.draw(renderer, w, h);
        SDL_RenderPresent(renderer);
    }

    for (Tileset& t : tilesets) {
        SDL_DestroyTexture(t.tex);
        SDL_DestroyTexture(t.checker);
    }
    SDL_FreeCursor(noCursor);
    SDL_FreeCursor(grabCursor);
    SDL_FreeCursor(brushCursor);
    SDL_FreeCursor(panCursor);
    SDL_FreeCursor(arrowCursor);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
