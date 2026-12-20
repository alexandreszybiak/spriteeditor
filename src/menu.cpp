#include "menu.h"
#include "text.h"

int ContextMenu::width() const {
    int w = 0;
    for (const char* s : ITEMS) w = SDL_max(w, textWidth(s, FONT_SCALE));
    return w + 2 * PAD + 40;
}

void ContextMenu::show(int sx, int sy, int worldX, int worldY, int sw, int sh) {
    open = true;
    wx = worldX; wy = worldY;
    x = SDL_min(sx, sw - width());   // keep it on screen
    y = SDL_min(sy, sh - COUNT * ITEM_H);
    hover = -1;
}

int ContextMenu::itemAt(int sx, int sy) const {
    if (sx < x || sx >= x + width() || sy < y) return -1;
    int i = (sy - y) / ITEM_H;
    return i < COUNT ? i : -1;
}

void ContextMenu::draw(SDL_Renderer* r) const {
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
