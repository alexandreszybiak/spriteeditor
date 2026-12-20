#include "tileset.h"
#include "config.h"
#include <cmath>
#include <cstdio>

void Tileset::cellAt(int wx, int wy, int& col, int& row) const {
    col = (int)std::floor((float)(wx - x) / tile);
    row = (int)std::floor((float)(wy - y) / tile);
}

int Tileset::tileIndexAt(int wx, int wy) const {
    if (!contains(wx, wy)) return -1;
    int col, row;
    cellAt(wx, wy, col, row);
    return row * cols() + col;
}

void Tileset::set(int wx, int wy, SDL_Color c) {
    if (!paintable() || !contains(wx, wy)) return;
    pixels[(wy - y) * w + (wx - x)] = c;
    dirty = true;
}

void Tileset::setCell(int col, int row, int index) {
    if (paintable() || col < 0 || row < 0 || col >= cols() || row >= rows()) return;
    tiles[(size_t)row * cols() + col] = index;
}

void Tileset::line(int x0, int y0, int x1, int y1, SDL_Color c) {
    forLine(x0, y0, x1, y1, [&](int px, int py) { set(px, py, c); });
}

void Tileset::lineCells(int x0, int y0, int x1, int y1, int index) {
    int c0, r0, c1, r1;
    cellAt(x0, y0, c0, r0);
    cellAt(x1, y1, c1, r1);
    forLine(c0, r0, c1, r1, [&](int col, int row) { setCell(col, row, index); });
}

bool createTileset(SDL_Renderer* r, std::vector<Tileset>& sets, int id, int wx, int wy,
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

void createTileMap(std::vector<Tileset>& sets, int id, int wx, int wy, int tilesetId, int tile) {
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

const Tileset* findTileset(const std::vector<Tileset>& sets, int id) {
    for (const Tileset& t : sets)
        if (t.paintable() && t.id == id) return &t;
    return nullptr;
}
