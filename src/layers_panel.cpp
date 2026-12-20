#include "layers_panel.h"
#include "text.h"
#include <cstdio>

int LayersPanel::layerAt(int sx, int sy, int sw, int sh, int count) const {
    if (!contains(sx, sw) || sy < HEADER_H || sy >= sh) return -1;
    int row = (sy - HEADER_H) / ROW_H + scroll;
    return row < count ? count - 1 - row : -1;
}

void LayersPanel::clampScroll(int sh, int count) {
    scroll = SDL_max(0, SDL_min(scroll, count - visibleRows(sh)));
}

void LayersPanel::scrollBy(int rows, int sh, int count) {
    scroll += rows;
    clampScroll(sh, count);
}

void LayersPanel::draw(SDL_Renderer* r, int sw, int sh, const std::vector<Tileset>& sets,
                       int hover, int selected) {
    const int count = (int)sets.size();
    clampScroll(sh, count);  // the window or the list may have shrunk
    const int x0 = sw - W;

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_Rect bar{x0, 0, W, sh};
    SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
    SDL_RenderFillRect(r, &bar);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
    SDL_RenderDrawLine(r, x0, 0, x0, sh - 1);

    SDL_SetRenderDrawColor(r, 160, 160, 172, 255);
    drawText(r, "LAYERS", x0 + PAD, PAD, FONT_SCALE);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);
    SDL_RenderDrawLine(r, x0 + 1, HEADER_H - 1, sw - 1, HEADER_H - 1);

    if (count == 0) {
        SDL_SetRenderDrawColor(r, 110, 110, 122, 255);
        drawText(r, "NONE", x0 + PAD, HEADER_H + PAD, FONT_SCALE);
        return;
    }

    SDL_Rect clip{x0 + 1, HEADER_H, W - 1, sh - HEADER_H};
    SDL_RenderSetClipRect(r, &clip);
    for (int row = scroll; row < count; ++row) {
        int y = HEADER_H + (row - scroll) * ROW_H;
        if (y >= sh) break;
        int i = count - 1 - row;
        const Tileset& t = sets[i];
        SDL_Rect rc{x0 + 1, y, W - 1, ROW_H};
        if (i == selected) {
            SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            SDL_RenderFillRect(r, &rc);
            SDL_Rect mark{x0 + 1, y, 3, ROW_H};  // selection color strip on the left edge
            SDL_SetRenderDrawColor(r, SELECT_COLOR.r, SELECT_COLOR.g, SELECT_COLOR.b, 255);
            SDL_RenderFillRect(r, &mark);
        } else if (i == hover) {
            SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
            SDL_RenderFillRect(r, &rc);
        }

        SDL_Color kc = t.paintable() ? FRAME_COLOR_ACTIVE : MAP_FRAME_COLOR_ACTIVE;
        SDL_Rect chip{x0 + PAD, y + PAD, CHIP, CHIP};
        SDL_SetRenderDrawColor(r, kc.r, kc.g, kc.b, 255);
        SDL_RenderFillRect(r, &chip);

        char name[32];
        std::snprintf(name, sizeof name, t.paintable() ? "Tileset %d" : "TileMap %d", t.id);
        SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
        drawText(r, name, chip.x + CHIP + PAD, y + PAD, FONT_SCALE);
    }
    SDL_RenderSetClipRect(r, nullptr);
}
