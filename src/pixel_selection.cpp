#include "pixel_selection.h"
#include "config.h"
#include "window_view.h"
#include <algorithm>
#include <cmath>

void PixelSelection::add(const Tileset& t, const std::vector<int>& indices) {
    if (!t.paintable() || indices.empty()) return;
    auto it = std::find_if(areas.begin(), areas.end(),
                           [&](const Area& a) { return a.tilesetId == t.id && a.matches(t); });
    if (it == areas.end()) {
        Area a;
        a.tilesetId = t.id;
        a.w = t.w; a.h = t.h; a.tile = t.tile;
        a.mask.assign((size_t)t.w * t.h, 0);
        it = areas.insert(areas.end(), std::move(a));
    }
    for (int i : indices) it->mask[i] = 1;
    it->findEdges();
}

void PixelSelection::Area::findEdges() {
    const int cols = w / tile, count = cols * (h / tile);
    counts.assign(count, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (mask[(size_t)y * w + x]) ++counts[y / tile * cols + x / tile];
    runs.assign(count, {});
    for (int i = 0; i < count; ++i) {
        if (counts[i] == 0 || counts[i] == tile * tile) continue;  // no edge inside
        // The edges between lines `a - 1` and `a` of the tile, consecutive ones joined.
        for (int vertical = 0; vertical < 2; ++vertical)
            for (int a = 1; a < tile; ++a)
                for (int b = 0, start = -1; b <= tile; ++b) {
                    const bool edge = b < tile &&
                        (vertical ? has(i, a - 1, b) != has(i, a, b) : has(i, b, a - 1) != has(i, b, a));
                    if (edge && start < 0) start = b;
                    if (!edge && start >= 0) {
                        runs[i].push_back(vertical ? Run{a, start, b - start, true}
                                                   : Run{start, a, b - start, false});
                        start = -1;
                    }
                }
    }
}

void PixelSelection::prune(const std::vector<Tileset>& sets) {
    areas.erase(std::remove_if(areas.begin(), areas.end(), [&](const Area& a) {
        const Tileset* t = findTileset(sets, a.tilesetId);
        return !t || !a.matches(*t);
    }), areas.end());
}

void PixelSelection::erasePixels(std::vector<Tileset>& sets) const {
    for (const Area& a : areas) {
        Tileset* t = findTileset(sets, a.tilesetId);
        if (!t || !a.matches(*t)) continue;
        for (size_t i = 0; i < a.mask.size(); ++i)
            if (a.mask[i] && t->pixels[i].a > 0) {  // already clear: not a change to undo
                t->pixels[i] = ERASE_COLOR;
                t->dirty = true;
            }
    }
}

void PixelSelection::draw(SDL_Renderer* r, const Camera& cam, const Tileset& t, int sw, int sh) const {
    const int tilesetId = t.paintable() ? t.id : t.tilesetId;
    auto it = std::find_if(areas.begin(), areas.end(),
                           [&](const Area& a) { return a.tilesetId == tilesetId; });
    if (it == areas.end() || it->tile != t.tile) return;
    const Area& a = *it;
    const int tile = t.tile;

    std::vector<SDL_Rect> dashes[2];  // black and white, alternating along each edge
    const int DASH = 4;               // screen px
    const int phase = (int)(SDL_GetTicks() / 120 % (2 * DASH));
    auto addRun = [&](int col, int row, const Run& run) {
        const int wx = t.x + col * tile + run.x, wy = t.y + row * tile + run.y;
        const SDL_Rect s = worldRect(cam, wx, wy, run.vertical ? 0 : run.len, run.vertical ? run.len : 0);
        const int across = run.vertical ? s.x : s.y;
        if (across < 0 || across >= (run.vertical ? sw : sh)) return;
        int p = SDL_max(0, run.vertical ? s.y : s.x);
        const int end = SDL_min(run.vertical ? sh : sw, run.vertical ? s.y + s.h : s.x + s.w);
        while (p < end) {
            const int q = p + across + phase;
            const int n = SDL_min(DASH - q % DASH, end - p);
            dashes[q / DASH % 2].push_back(run.vertical ? SDL_Rect{across, p, 1, n}
                                                        : SDL_Rect{p, across, n, 1});
            p += n;
        }
    };
    // The tile a cell of the window shows, -1 outside the window or where it shows none.
    auto tileAt = [&](int col, int row) {
        if (col < 0 || row < 0 || col >= t.cols() || row >= t.rows()) return -1;
        return t.paintable() ? row * t.cols() + col : t.cellTile(col, row);
    };
    // The edges between the cell and the one before it (left or above), where they differ.
    auto addBorder = [&](int col, int row, bool vertical) {
        const int here = tileAt(col, row);
        const int before = vertical ? tileAt(col - 1, row) : tileAt(col, row - 1);
        for (int b = 0, start = -1; b <= tile; ++b) {
            const bool edge = b < tile &&
                (vertical ? a.has(here, 0, b) != a.has(before, tile - 1, b)
                          : a.has(here, b, 0) != a.has(before, b, tile - 1));
            if (edge && start < 0) start = b;
            if (!edge && start >= 0) {
                addRun(col, row, vertical ? Run{0, start, b - start, true} : Run{start, 0, b - start, false});
                start = -1;
            }
        }
    };

    // Only the cells on screen, and one past the last for the window's right and bottom edges.
    const int c0 = SDL_max(0, (int)std::floor((cam.toWorldX(0) - t.x) / tile));
    const int r0 = SDL_max(0, (int)std::floor((cam.toWorldY(0) - t.y) / tile));
    const int c1 = SDL_min(t.cols(), (int)std::floor((cam.toWorldX((float)sw) - t.x) / tile));
    const int r1 = SDL_min(t.rows(), (int)std::floor((cam.toWorldY((float)sh) - t.y) / tile));
    for (int row = r0; row <= r1; ++row)
        for (int col = c0; col <= c1; ++col) {
            addBorder(col, row, true);
            addBorder(col, row, false);
            const int index = tileAt(col, row);
            if (index < 0 || index >= (int)a.runs.size()) continue;
            for (const Run& run : a.runs[index]) addRun(col, row, run);
        }

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    for (int k = 0; k < 2; ++k) {
        const Uint8 v = k ? 255 : 0;
        SDL_SetRenderDrawColor(r, v, v, v, 255);
        if (!dashes[k].empty()) SDL_RenderFillRects(r, dashes[k].data(), (int)dashes[k].size());
    }
}
