#include "window_view.h"
#include "config.h"
#include "text.h"
#include <cmath>
#include <cstdio>

SDL_Rect worldRect(const Camera& cam, int wx, int wy, int ww, int wh) {
    int x0 = (int)std::lround(cam.toScreenX((float)wx));
    int y0 = (int)std::lround(cam.toScreenY((float)wy));
    int x1 = (int)std::lround(cam.toScreenX((float)(wx + ww)));
    int y1 = (int)std::lround(cam.toScreenY((float)(wy + wh)));
    return SDL_Rect{x0, y0, x1 - x0, y1 - y0};
}

TilesetLayout layoutOf(const Camera& cam, const Tileset& t) {
    TilesetLayout l;
    l.body  = worldRect(cam, t.x, t.y, t.w, t.h);
    l.frame = {l.body.x - FRAME_BORDER, l.body.y - TITLE_H,
               l.body.w + 2 * FRAME_BORDER, l.body.h + TITLE_H + FRAME_BORDER};
    l.title = {l.frame.x, l.frame.y, l.frame.w, TITLE_H};
    return l;
}

Hit hitTest(const std::vector<Tileset>& sets, const Camera& cam, int sx, int sy) {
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

void drawTileset(SDL_Renderer* r, const Camera& cam, const Tileset& t, const Tileset* source,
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
    SDL_Color fc = t.paintable() ? (active ? FRAME_COLOR_ACTIVE : FRAME_COLOR)
                                 : (active ? MAP_FRAME_COLOR_ACTIVE : MAP_FRAME_COLOR);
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
