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

static bool sameColor(SDL_Color a, SDL_Color b) {
    if (a.a == 0 && b.a == 0) return true;  // transparent is transparent, whatever its RGB
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// Flood fill over the w x h pixels of a window. `at(px, py)` is the index in `dst` of the pixel
// shown at window pixel (px, py), -1 where none is shown. The pixels to change are all found
// before any is written, so a pixel of `dst` shown in several places is judged by its old color.
// True if anything changed.
template <class At>
static bool fillPixels(std::vector<SDL_Color>& dst, int w, int h, int px, int py, SDL_Color c,
                       bool contiguous, At at) {
    if (px < 0 || py < 0 || px >= w || py >= h) return false;
    const int seed = at(px, py);
    if (seed < 0) return false;
    const SDL_Color target = dst[seed];
    if (sameColor(target, c)) return false;  // nothing would change
    auto matches = [&](int i) { return i >= 0 && sameColor(dst[i], target); };
    std::vector<int> hits;
    if (!contiguous) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int i = at(x, y);
                if (matches(i)) hits.push_back(i);
            }
    } else {
        std::vector<bool> seen((size_t)w * h);
        std::vector<SDL_Point> todo{{px, py}};
        seen[(size_t)py * w + px] = true;
        while (!todo.empty()) {
            SDL_Point p = todo.back();
            todo.pop_back();
            if (!matches(at(p.x, p.y))) continue;
            hits.push_back(at(p.x, p.y));
            const SDL_Point next[4] = {{p.x - 1, p.y}, {p.x + 1, p.y}, {p.x, p.y - 1}, {p.x, p.y + 1}};
            for (SDL_Point n : next) {
                if (n.x < 0 || n.y < 0 || n.x >= w || n.y >= h) continue;
                size_t s = (size_t)n.y * w + n.x;
                if (!seen[s]) { seen[s] = true; todo.push_back(n); }
            }
        }
    }
    for (int i : hits) dst[i] = c;
    return !hits.empty();
}

void Tileset::fill(int wx, int wy, SDL_Color c, bool contiguous) {
    if (!paintable()) return;
    if (fillPixels(pixels, w, h, wx - x, wy - y, c, contiguous,
                   [&](int px, int py) { return py * w + px; }))
        dirty = true;
}

void Tileset::fillThrough(Tileset& source, int wx, int wy, SDL_Color c, bool contiguous) const {
    if (paintable()) return;
    auto at = [&](int px, int py) {
        int tx, ty;
        return sourcePixel(x + px, y + py, &source, tx, ty) ? ty * source.w + tx : -1;
    };
    if (fillPixels(source.pixels, w, h, wx - x, wy - y, c, contiguous, at)) source.dirty = true;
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

int remapTileIndex(int index, int oldCols, int oldRows, int dCol, int dRow, int newCols, int newRows) {
    if (index < 0 || index >= oldCols * oldRows) return Tileset::EMPTY_TILE;
    int col = index % oldCols - dCol, row = index / oldCols - dRow;
    if (col < 0 || row < 0 || col >= newCols || row >= newRows) return Tileset::EMPTY_TILE;
    return row * newCols + col;
}

// The cells (or frames) of a tilemap (or animation viewer) using a tileset.
static const std::vector<int>& usedTiles(const Tileset& u) { return u.isMap() ? u.tiles : u.frames; }
static std::vector<int>& usedTiles(Tileset& u) { return u.isMap() ? u.tiles : u.frames; }

ResizeLoss resizeLoss(const std::vector<Tileset>& sets, int index, int x, int y, int cols, int rows) {
    const Tileset& t = sets[index];
    ResizeLoss loss;
    const int dCol = (x - t.x) / t.tile, dRow = (y - t.y) / t.tile;
    for (int row = 0; row < t.rows(); ++row)
        for (int col = 0; col < t.cols(); ++col) {
            int nc = col - dCol, nr = row - dRow;
            if (nc >= 0 && nr >= 0 && nc < cols && nr < rows) continue;  // kept
            if (t.isMap()) {
                if (t.tiles[(size_t)row * t.cols() + col] != Tileset::EMPTY_TILE) ++loss.tiles;
            } else if (t.paintable()) {
                bool opaque = false;
                for (int py = 0; py < t.tile && !opaque; ++py)
                    for (int px = 0; px < t.tile && !opaque; ++px)
                        opaque = t.pixels[(size_t)(row * t.tile + py) * t.w + col * t.tile + px].a > 0;
                if (opaque) ++loss.tiles;
            }
        }
    if (t.paintable())
        for (const Tileset& u : sets)
            if (!u.paintable() && u.tilesetId == t.id)
                for (int i : usedTiles(u))
                    if (i >= 0 && i < t.tileCount() &&
                        remapTileIndex(i, t.cols(), t.rows(), dCol, dRow, cols, rows) == Tileset::EMPTY_TILE)
                        ++loss.cells;
    return loss;
}

bool resizeWindow(SDL_Renderer* r, std::vector<Tileset>& sets, int index, int x, int y,
                  int cols, int rows) {
    Tileset& t = sets[index];
    if (cols < 1 || rows < 1 || (!t.paintable() && !t.isMap())) return false;
    const int dCol = (x - t.x) / t.tile, dRow = (y - t.y) / t.tile;
    const int oldCols = t.cols(), oldRows = t.rows();
    const int nw = cols * t.tile, nh = rows * t.tile;
    if (t.paintable()) {
        // Copy the pixels that stay, at their new place in the texture.
        std::vector<SDL_Color> pixels((size_t)nw * nh, SDL_Color{0, 0, 0, 0});
        for (int py = 0; py < nh; ++py) {
            int oy = py + (y - t.y);
            if (oy < 0 || oy >= t.h) continue;
            for (int px = 0; px < nw; ++px) {
                int ox = px + (x - t.x);
                if (ox >= 0 && ox < t.w) pixels[(size_t)py * nw + px] = t.pixels[(size_t)oy * t.w + ox];
            }
        }
        SDL_Texture* oldTex = t.tex;
        const int ow = t.w, oh = t.h;
        t.w = nw; t.h = nh;
        if (!createTexture(r, t)) {
            t.w = ow; t.h = oh; t.tex = oldTex;
            return false;
        }
        SDL_DestroyTexture(oldTex);
        t.pixels.swap(pixels);
        for (Tileset& u : sets)  // keep tilemaps and viewers showing the same tiles
            if (!u.paintable() && u.tilesetId == t.id)
                for (int& i : usedTiles(u))
                    i = remapTileIndex(i, oldCols, oldRows, dCol, dRow, cols, rows);
    } else {
        std::vector<int> cells((size_t)cols * rows, Tileset::EMPTY_TILE);
        for (int row = 0; row < rows; ++row)
            for (int col = 0; col < cols; ++col) {
                int oc = col + dCol, orow = row + dRow;
                if (oc >= 0 && orow >= 0 && oc < oldCols && orow < oldRows)
                    cells[(size_t)row * cols + col] = t.tiles[(size_t)orow * oldCols + oc];
            }
        t.tiles.swap(cells);
        t.w = nw; t.h = nh;
    }
    t.x = x; t.y = y;
    return true;
}
