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
    return layoutOf(cam, t.x, t.y, t.w, t.h);
}

TilesetLayout layoutOf(const Camera& cam, int wx, int wy, int ww, int wh) {
    TilesetLayout l;
    l.body  = worldRect(cam, wx, wy, ww, wh);
    l.frame = {l.body.x - FRAME_BORDER, l.body.y - TITLE_H,
               l.body.w + 2 * FRAME_BORDER, l.body.h + TITLE_H + FRAME_BORDER};
    l.title = {l.frame.x, l.frame.y, l.frame.w, TITLE_H};
    return l;
}

// The edges of window layout `l` that screen point (sx, sy) grabs: its left, right or bottom
// border (the side borders below the title bar), the top FRAME_BORDER px of its title bar, or up
// to RESIZE_GRAB px outside the frame; near a corner, both of its edges.
static int edgesAt(const TilesetLayout& l, int sx, int sy) {
    const SDL_Rect& f = l.frame;
    if (sx < f.x - RESIZE_GRAB || sx >= f.x + f.w + RESIZE_GRAB ||
        sy < f.y - RESIZE_GRAB || sy >= f.y + f.h + RESIZE_GRAB) return 0;
    const bool besideFrame = sx < f.x || sx >= f.x + f.w;
    int edges = 0;
    if (sy < f.y + FRAME_BORDER) edges |= EDGE_TOP;
    if (sy >= l.body.y || besideFrame) {  // the rest of the title bar moves the window
        if (sx < l.body.x) edges |= EDGE_LEFT;
        if (sx >= l.body.x + l.body.w) edges |= EDGE_RIGHT;
    }
    if (sy >= l.body.y + l.body.h) edges |= EDGE_BOTTOM;
    if (!edges) return 0;  // over the canvas or the title bar
    // Near a corner, both of its edges.
    if (edges & (EDGE_TOP | EDGE_BOTTOM)) {
        if (sx < f.x + RESIZE_CORNER) edges |= EDGE_LEFT;
        if (sx >= f.x + f.w - RESIZE_CORNER) edges |= EDGE_RIGHT;
    }
    if (edges & (EDGE_LEFT | EDGE_RIGHT)) {
        if (sy < f.y + RESIZE_CORNER) edges |= EDGE_TOP;
        if (sy >= f.y + f.h - RESIZE_CORNER) edges |= EDGE_BOTTOM;
    }
    return edges;
}

Hit hitTest(const std::vector<Tileset>& sets, const Camera& cam, int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = (int)sets.size() - 1; i >= 0; --i) {
        TilesetLayout l = layoutOf(cam, sets[i]);
        const int edges = resizable(sets[i]) ? edgesAt(l, sx, sy) : 0;
        if (edges) return {i, Part::Border, edges};  // also the title bar's top edge
        if (!SDL_PointInRect(&p, &l.frame)) continue;
        if (SDL_PointInRect(&p, &l.title)) return {i, Part::Title};
        if (SDL_PointInRect(&p, &l.body))  return {i, Part::Body};
        return {i, Part::Border};
    }
    return {};
}

static void drawFrame(SDL_Renderer* r, const TilesetLayout& l, const Tileset& t,
                      const Tileset* source, bool active, const SDL_Rect* above, int aboveCount) {
    const SDL_Rect& dst = l.body;
    // Window frame: drop shadow, colored border with a thick title bar, title text. The body is
    // left unfilled so the background shows through it: the shadow only runs along the outside
    // right and bottom edges, and the border is drawn as strips around the body.
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 80);
    const int so = 4;  // shadow offset
    SDL_Rect shadows[2] = {
        {l.frame.x + l.frame.w, l.frame.y + so, so, l.frame.h},       // right
        {l.frame.x + so, l.frame.y + l.frame.h, l.frame.w - so, so},  // bottom
    };
    SDL_RenderFillRects(r, shadows, 2);
    SDL_Color fc = t.paintable() ? (active ? FRAME_COLOR_ACTIVE : FRAME_COLOR)
                 : t.isMap()     ? (active ? MAP_FRAME_COLOR_ACTIVE : MAP_FRAME_COLOR)
                                 : (active ? ANIM_FRAME_COLOR_ACTIVE : ANIM_FRAME_COLOR);
    SDL_SetRenderDrawColor(r, fc.r, fc.g, fc.b, 255);
    SDL_Rect border[4] = {
        l.title,                                                     // top (title bar)
        {l.frame.x, dst.y, FRAME_BORDER, dst.h},                     // left
        {dst.x + dst.w, dst.y, FRAME_BORDER, dst.h},                 // right
        {l.frame.x, dst.y + dst.h, l.frame.w, FRAME_BORDER},         // bottom
    };
    SDL_RenderFillRects(r, border, 4);
    // The parts of the border under windows on top of this one are grey: they show through the
    // canvases of those windows.
    SDL_SetRenderDrawColor(r, COVERED_FRAME_COLOR.r, COVERED_FRAME_COLOR.g, COVERED_FRAME_COLOR.b, 255);
    for (int k = 0; k < aboveCount; ++k)
        for (const SDL_Rect& b : border) {
            SDL_Rect covered;
            if (SDL_IntersectRect(&b, &above[k], &covered)) SDL_RenderFillRect(r, &covered);
        }
    SDL_SetRenderDrawColor(r, 255, 255, 255, 40);  // subtle highlight along the top edge
    SDL_RenderDrawLine(r, l.frame.x, l.frame.y, l.frame.x + l.frame.w - 1, l.frame.y);

    std::string titleText = t.name;  // tilemaps and viewers also name the tileset they use
    if (!t.paintable()) titleText += " - " + (source ? source->name : std::string("No tileset"));
    const char* title = titleText.c_str();
    SDL_Rect clip{l.title.x + 6, l.title.y, SDL_max(0, l.title.w - 12), l.title.h};
    SDL_RenderSetClipRect(r, &clip);  // long titles get cut off at small zoom
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, title, l.title.x + 8, l.title.y + (TITLE_H - TEXT_H) / 2);
    SDL_RenderSetClipRect(r, nullptr);
}

void drawTileset(SDL_Renderer* r, const Camera& cam, const Tileset& t, const Tileset* source,
                 int sw, int sh, bool active, bool chrome, const SDL_Rect* above, int aboveCount) {
    TilesetLayout l = layoutOf(cam, t);
    const SDL_Rect& dst = l.body;
    SDL_Rect screen{0, 0, sw, sh};
    if (!SDL_HasIntersection(&l.frame, &screen)) return;

    if (chrome) drawFrame(r, l, t, source, active, above, aboveCount);

    if (t.paintable()) {
        SDL_RenderCopy(r, t.tex, nullptr, &dst);
    } else if (t.isMap()) {
        // TileMap: each cell shows the tile of `source` its index points at.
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
    } else if (t.isViewer()) {
        // AnimationViewer: the tile of its current frame.
        int index = t.cellTile(0, 0);
        if (source && source->tile == t.tile && index >= 0 && index < source->tileCount()) {
            SDL_Rect src = source->tileRect(index);
            SDL_RenderCopy(r, source->tex, &src, &dst);
        }
    }

    // Tile boundaries inside the canvas; skipped when tiles are too small on screen to see.
    if (!chrome || t.tile * cam.zoom < 4) return;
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

namespace ViewerBar {

// "current / count" frame counter, after the buttons.
static std::string label(const Tileset& t) {
    return std::to_string(t.frame + 1) + " / " + std::to_string(t.frames.size());
}

static int labelX(const TilesetLayout& l) {
    return l.frame.x + PAD + COUNT * (BTN + PAD) + 4;
}

SDL_Rect bar(const TilesetLayout& l, const Tileset& t) {
    int need = labelX(l) - l.frame.x + textWidth(label(t).c_str()) + 6;
    return SDL_Rect{l.frame.x, l.frame.y + l.frame.h, SDL_max(l.frame.w, need), BTN + 2 * PAD};
}

SDL_Rect button(const TilesetLayout& l, int i) {
    return SDL_Rect{l.frame.x + PAD + i * (BTN + PAD), l.frame.y + l.frame.h + PAD, BTN, BTN};
}

int buttonAt(const TilesetLayout& l, int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = 0; i < COUNT; ++i) {
        SDL_Rect b = button(l, i);
        if (SDL_PointInRect(&p, &b)) return i;
    }
    return -1;
}

// Icons drawn as filled shapes, so they stay centered whatever the font.
static void drawIcon(SDL_Renderer* r, int i, const SDL_Rect& btn) {
    int cx = btn.x + btn.w / 2, cy = btn.y + btn.h / 2;
    if (i == ADD) {
        const int arm = 6, thick = 2;
        SDL_Rect plus[2] = {
            {cx - arm, cy - thick / 2, 2 * arm, thick},
            {cx - thick / 2, cy - arm, thick, 2 * arm},
        };
        SDL_RenderFillRects(r, plus, 2);
        return;
    }
    if (i == STOP) {
        SDL_Rect sq{cx - 5, cy - 5, 10, 10};
        SDL_RenderFillRect(r, &sq);
        return;
    }
    // Triangle with its tip at x = `tip`, pointing left (dir -1) or right (dir +1), `half` + 1
    // columns wide: one vertical line per column.
    auto triangle = [&](int tip, int dir, int half) {
        for (int k = 0; k <= half; ++k)
            SDL_RenderDrawLine(r, tip - dir * k, cy - k, tip - dir * k, cy + k);
    };
    if (i == PLAY) { triangle(cx + 4, +1, 7); return; }
    // PREV: |<, NEXT: >|
    const int dir = i == PREV ? -1 : +1;
    triangle(cx + dir * 2, dir, 5);
    SDL_Rect bar{i == PREV ? cx - 5 : cx + 3, cy - 5, 2, 11};
    SDL_RenderFillRect(r, &bar);
}

void draw(SDL_Renderer* r, const TilesetLayout& l, const Tileset& t, int hover) {
    SDL_Rect b = bar(l, t);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 80);  // drop shadow, like the window frame's
    const int so = 4;
    SDL_Rect shadows[2] = {
        {b.x + b.w, b.y + so, so, b.h},
        {b.x + so, b.y + b.h, b.w - so, so},
    };
    SDL_RenderFillRects(r, shadows, 2);
    SDL_SetRenderDrawColor(r, ANIM_FRAME_COLOR.r, ANIM_FRAME_COLOR.g, ANIM_FRAME_COLOR.b, 255);
    SDL_RenderFillRect(r, &b);

    for (int i = 0; i < COUNT; ++i) {
        SDL_Rect btn = button(l, i);
        if (i == PLAY && t.playing) {  // lit while the animation plays
            SDL_SetRenderDrawColor(r, 0, 0, 0, i == hover ? 70 : 90);
            SDL_RenderFillRect(r, &btn);
        } else if (i == hover) {
            SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
            SDL_RenderFillRect(r, &btn);
        }
        SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
        drawIcon(r, i, btn);
    }
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, label(t).c_str(), labelX(l), b.y + (b.h - TEXT_H) / 2);
}

}  // namespace ViewerBar
