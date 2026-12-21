#include "tileset.h"
#include "config.h"
#include <algorithm>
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

int Tileset::cellTile(int col, int row) const {
    if (col < 0 || row < 0 || col >= cols() || row >= rows()) return EMPTY_TILE;
    if (isMap()) return tiles[(size_t)row * cols() + col];
    if (isViewer() && frame >= 0 && frame < (int)frames.size()) return frames[frame];
    return EMPTY_TILE;
}

bool Tileset::opaqueAt(int wx, int wy, const Tileset* source) const {
    if (!contains(wx, wy)) return false;
    if (paintable()) return pixels[(size_t)(wy - y) * w + (wx - x)].a > 0;
    // TileMap / AnimationViewer: the pixel of the tile its cell shows.
    int tx, ty;
    return sourcePixel(wx, wy, source, tx, ty) && source->pixels[(size_t)ty * source->w + tx].a > 0;
}

bool Tileset::sourcePixel(int wx, int wy, const Tileset* source, int& tx, int& ty) const {
    // Tiles are drawn only when the sizes match.
    if (paintable() || !contains(wx, wy) || !source || source->tile != tile) return false;
    int col, row;
    cellAt(wx, wy, col, row);
    int index = cellTile(col, row);
    if (index < 0 || index >= source->tileCount()) return false;
    SDL_Rect src = source->tileRect(index);
    tx = src.x + (wx - x) - col * tile;
    ty = src.y + (wy - y) - row * tile;
    return true;
}

void Tileset::set(int wx, int wy, SDL_Color c) {
    if (!paintable() || !contains(wx, wy)) return;
    pixels[(wy - y) * w + (wx - x)] = c;
    dirty = true;
}

std::vector<SDL_Color> Tileset::tilePixels(int index) const {
    std::vector<SDL_Color> out;
    if (!paintable() || index < 0 || index >= tileCount()) return out;
    SDL_Rect r = tileRect(index);
    out.reserve((size_t)tile * tile);
    for (int ty = 0; ty < tile; ++ty)
        for (int tx = 0; tx < tile; ++tx)
            out.push_back(pixels[(size_t)(r.y + ty) * w + (r.x + tx)]);
    return out;
}

void Tileset::offsetTile(int index, const std::vector<SDL_Color>& original, int dx, int dy) {
    if (!paintable() || index < 0 || index >= tileCount() ||
        original.size() != (size_t)tile * tile) return;
    SDL_Rect r = tileRect(index);
    dx = ((dx % tile) + tile) % tile;  // wrap into 0..tile-1, negatives included
    dy = ((dy % tile) + tile) % tile;
    for (int ty = 0; ty < tile; ++ty)
        for (int tx = 0; tx < tile; ++tx) {
            int nx = (tx + dx) % tile, ny = (ty + dy) % tile;
            pixels[(size_t)(r.y + ny) * w + (r.x + nx)] = original[(size_t)ty * tile + tx];
        }
    dirty = true;
}

void Tileset::setCell(int col, int row, int index) {
    if (col < 0 || row < 0 || col >= cols() || row >= rows()) return;
    if (isMap()) tiles[(size_t)row * cols() + col] = index;
    else if (isViewer() && frame >= 0 && frame < (int)frames.size()) frames[frame] = index;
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

void Tileset::lineThrough(Tileset& source, int x0, int y0, int x1, int y1, SDL_Color c) const {
    forLine(x0, y0, x1, y1, [&](int px, int py) {
        int tx, ty;
        if (sourcePixel(px, py, &source, tx, ty)) source.set(source.x + tx, source.y + ty, c);
    });
}

bool createTileset(SDL_Renderer* r, std::vector<Tileset>& sets, int id, int wx, int wy,
                   int tile, int cols, int rows) {
    Tileset t;
    t.id = id;
    t.name = "Tileset " + std::to_string(id);
    t.x = wx; t.y = wy; t.tile = tile; t.w = tile * cols; t.h = tile * rows;
    t.pixels.assign((size_t)t.w * t.h, SDL_Color{0, 0, 0, 0});
    if (!createTexture(r, t)) return false;
    sets.push_back(std::move(t));
    return true;
}

bool createTexture(SDL_Renderer* r, Tileset& t) {
    t.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, t.w, t.h);
    if (!t.tex) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetTextureBlendMode(t.tex, SDL_BLENDMODE_BLEND);
    t.dirty = true;  // its pixels are uploaded before the next frame is drawn
    return true;
}

void createTileMap(std::vector<Tileset>& sets, int id, int wx, int wy, int tilesetId, int tile,
                   int cols, int rows) {
    Tileset t;
    t.kind = Tileset::Kind::TileMap;
    t.id = id;
    t.name = "TileMap " + std::to_string(id);
    t.tilesetId = tilesetId;
    t.x = wx; t.y = wy; t.tile = tile;
    t.w = tile * cols;
    t.h = tile * rows;
    t.dirty = false;
    t.tiles.assign((size_t)t.tileCount(), Tileset::EMPTY_TILE);
    sets.push_back(std::move(t));
}

void createAnimationViewer(std::vector<Tileset>& sets, int id, int wx, int wy, int tilesetId,
                           int tile) {
    Tileset t;
    t.kind = Tileset::Kind::AnimationViewer;
    t.id = id;
    t.name = "Animation " + std::to_string(id);
    t.tilesetId = tilesetId;
    t.x = wx; t.y = wy; t.tile = tile;
    t.w = t.h = tile;
    t.dirty = false;
    t.frames.assign(1, Tileset::EMPTY_TILE);
    sets.push_back(std::move(t));
}

const Tileset* findTileset(const std::vector<Tileset>& sets, int id) {
    for (const Tileset& t : sets)
        if (t.paintable() && t.id == id) return &t;
    return nullptr;
}

Tileset* findTileset(std::vector<Tileset>& sets, int id) {
    return const_cast<Tileset*>(findTileset(static_cast<const std::vector<Tileset>&>(sets), id));
}

int findWindow(const std::vector<Tileset>& sets, WindowRef ref) {
    for (int i = 0; i < (int)sets.size(); ++i)
        if (sets[i].kind == ref.kind && sets[i].id == ref.id) return i;
    return -1;
}

void deleteWindow(std::vector<Tileset>& sets, int index) {
    const Tileset::Kind kind = sets[index].kind;
    const int id = sets[index].id;
    auto gone = [&](const Tileset& t) {
        if (kind == Tileset::Kind::Tileset)  // the tileset and every window that uses it
            return t.paintable() ? t.id == id : t.tilesetId == id;
        return t.kind == kind && t.id == id;
    };
    for (Tileset& t : sets)
        if (gone(t) && t.tex) SDL_DestroyTexture(t.tex);
    sets.erase(std::remove_if(sets.begin(), sets.end(), gone), sets.end());
}

int pickWindow(const std::vector<Tileset>& sets, int wx, int wy) {
    for (int i = (int)sets.size() - 1; i >= 0; --i) {
        const Tileset& t = sets[i];
        const Tileset* source = t.paintable() ? nullptr : findTileset(sets, t.tilesetId);
        if (t.opaqueAt(wx, wy, source)) return i;
    }
    return -1;
}
