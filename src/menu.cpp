#include "menu.h"
#include "text.h"

int ContextMenu::width() const {
    int w = 0;
    for (const char* s : ITEMS) w = SDL_max(w, textWidth(s));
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
        drawText(r, ITEMS[i], x + PAD, y + i * ITEM_H + PAD);
    }
    SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
    SDL_RenderDrawRect(r, &box);
}

// ---- MenuBar ----

SDL_Rect MenuBar::titleRect(int menu) {
    int x = 0;
    for (int i = 0; i < menu; ++i) x += textWidth(MENUS[i].title) + 2 * PAD;
    return SDL_Rect{x, 0, textWidth(MENUS[menu].title) + 2 * PAD, MENU_BAR_H};
}

int MenuBar::titleAt(int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = 0; i < MENU_COUNT; ++i) {
        SDL_Rect t = titleRect(i);
        if (SDL_PointInRect(&p, &t)) return i;
    }
    return -1;
}

SDL_Rect MenuBar::box() const {
    if (!isOpen()) return SDL_Rect{0, 0, 0, 0};
    const Menu& m = MENUS[open];
    int labels = 0, shortcuts = 0;
    for (int i = 0; i < m.count; ++i) {
        labels = SDL_max(labels, textWidth(m.items[i].label));
        shortcuts = SDL_max(shortcuts, textWidth(m.items[i].shortcut));
    }
    return SDL_Rect{titleRect(open).x, MENU_BAR_H, labels + 30 + shortcuts + 2 * PAD,
                    m.count * ITEM_H};
}

int MenuBar::itemAt(int sx, int sy) const {
    SDL_Point p{sx, sy};
    SDL_Rect b = box();
    return SDL_PointInRect(&p, &b) ? (sy - b.y) / ITEM_H : -1;
}

MenuAction MenuBar::actionAt(int sx, int sy) const {
    int i = itemAt(sx, sy);
    return i >= 0 ? MENUS[open].items[i].action : MenuAction::None;
}

void MenuBar::draw(SDL_Renderer* r, int sw, int mx, int my, bool hover, bool canUndo,
                   bool canRedo) const {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_Rect bar{0, 0, sw, MENU_BAR_H};
    SDL_SetRenderDrawColor(r, 32, 32, 39, 255);
    SDL_RenderFillRect(r, &bar);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the panels
    SDL_RenderDrawLine(r, 0, MENU_BAR_H - 1, sw - 1, MENU_BAR_H - 1);
    const int hot = hover ? titleAt(mx, my) : -1;
    for (int i = 0; i < MENU_COUNT; ++i) {
        SDL_Rect t = titleRect(i);
        if (i == open || i == hot) {
            if (i == open) SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            else           SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
            SDL_RenderFillRect(r, &t);
        }
        SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
        drawText(r, MENUS[i].title, t.x + PAD, (MENU_BAR_H - TEXT_H) / 2);
    }
    if (!isOpen()) return;

    const SDL_Rect b = box();
    SDL_SetRenderDrawColor(r, 0, 0, 0, 90);  // drop shadow
    SDL_Rect shadow{b.x + 3, b.y + 3, b.w, b.h};
    SDL_RenderFillRect(r, &shadow);
    SDL_SetRenderDrawColor(r, 44, 44, 52, 255);
    SDL_RenderFillRect(r, &b);
    const int hotItem = hover ? itemAt(mx, my) : -1;
    for (int i = 0; i < MENUS[open].count; ++i) {
        const Item& item = MENUS[open].items[i];
        const bool enabled = item.action == MenuAction::Undo ? canUndo
                           : item.action == MenuAction::Redo ? canRedo : true;
        const int y = b.y + i * ITEM_H, textY = y + (ITEM_H - TEXT_H) / 2;
        if (i == hotItem && enabled) {
            SDL_Rect hl{b.x + 1, y + 1, b.w - 2, ITEM_H - 2};
            SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            SDL_RenderFillRect(r, &hl);
        }
        const Uint8 fg = enabled ? 230 : 110;
        SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 255);
        drawText(r, item.label, b.x + PAD, textY);
        SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 170);
        drawText(r, item.shortcut, b.x + b.w - PAD - textWidth(item.shortcut), textY);
    }
    SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
    SDL_RenderDrawRect(r, &b);
}
