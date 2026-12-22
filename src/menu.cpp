#include "menu.h"
#include "text.h"
#include "toolbox.h"

// The file name and the folder of a path, as the File menu shows a recent project.
static std::string nameOf(const std::string& path) {
    return path.substr(path.find_last_of("/\\") + 1);  // npos + 1 is 0: all of it
}
static std::string folderOf(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

// `s` cut to fit `maxW` pixels, with "..." for the part removed: its start or its end.
static std::string shorten(std::string s, int maxW, bool cutStart) {
    if (textWidth(s.c_str()) <= maxW) return s;
    while (!s.empty()) {
        if (cutStart) s.erase(0, 1);
        else          s.pop_back();
        const std::string cut = cutStart ? "..." + s : s + "...";
        if (textWidth(cut.c_str()) <= maxW) return cut;
    }
    return "...";
}

int ContextMenu::height() const {
    if (palette) return (PALETTE_SIZE + PALETTE_COLS - 1) / PALETTE_COLS * CELL + PAD;
    return (int)items.size() * ITEM_H;
}

int ContextMenu::width() const {
    if (palette) return PALETTE_COLS * CELL + PAD;
    int labels = 0, shortcuts = 0;
    for (const Item& i : items) {
        labels = SDL_max(labels, textWidth(i.label));
        shortcuts = SDL_max(shortcuts, textWidth(i.shortcut));
    }
    return labels + 2 * PAD + SDL_max(40, shortcuts + 24);
}

void ContextMenu::showCanvas(int sx, int sy, int worldX, int worldY, int sw, int sh) {
    wx = worldX; wy = worldY;
    palette = false;
    items = {{"Add Tileset", Action::AddTileset, true},
             {"Add TileMap", Action::AddTileMap, true},
             {"Add AnimationViewer", Action::AddViewer, true}};
    place(sx, sy, sw, sh);
}

void ContextMenu::showTile(int sx, int sy, int tileset, int index, bool canPaste, int sw, int sh) {
    tilesetId = tileset; tile = index;
    palette = false;
    items = {{"Copy", Action::CopyTile, true, "Ctrl+C"},
             {"Paste", Action::PasteTile, canPaste, "Ctrl+V"},
             {"Rotate", Action::RotateTile, true, "R"},
             {"Mirror", Action::MirrorTile, true}};
    place(sx, sy, sw, sh);
}

void ContextMenu::showLayer(int sx, int sy, int sw, int sh) {
    palette = false;
    items = {{"Delete", Action::DeleteLayer, true},
             {"Duplicate", Action::DuplicateLayer, true, "Ctrl+J"}};
    place(sx, sy, sw, sh);
}

void ContextMenu::showOverlay(int sx, int sy, SDL_Color color, int sw, int sh) {
    items.clear();
    palette = true;
    current = color;
    place(sx, sy, sw, sh);
}

void ContextMenu::place(int sx, int sy, int sw, int sh) {
    open = true;
    x = SDL_min(sx, sw - width());   // keep it on screen
    y = SDL_min(sy, sh - height());
    hover = -1;
}

int ContextMenu::itemAt(int sx, int sy) const {
    if (palette) {
        const int px = sx - x - PAD / 2, py = sy - y - PAD / 2;
        if (px < 0 || py < 0 || px >= PALETTE_COLS * CELL) return -1;
        const int i = py / CELL * PALETTE_COLS + px / CELL;
        return i < PALETTE_SIZE ? i : -1;
    }
    if (sx < x || sx >= x + width() || sy < y) return -1;
    int i = (sy - y) / ITEM_H;
    return i < (int)items.size() ? i : -1;
}

void ContextMenu::draw(SDL_Renderer* r) const {
    SDL_Rect box{x, y, width(), height()};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 90);  // drop shadow
    SDL_Rect shadow{box.x + 3, box.y + 3, box.w, box.h};
    SDL_RenderFillRect(r, &shadow);
    SDL_SetRenderDrawColor(r, 44, 44, 52, 255);
    SDL_RenderFillRect(r, &box);
    for (int i = 0; palette && i < PALETTE_SIZE; ++i) {
        const SDL_Color c = PALETTE[i];
        SDL_Rect s{x + PAD / 2 + i % PALETTE_COLS * CELL + (CELL - SWATCH) / 2,
                   y + PAD / 2 + i / PALETTE_COLS * CELL + (CELL - SWATCH) / 2, SWATCH, SWATCH};
        drawSwatch(r, s, c, c.r == current.r && c.g == current.g && c.b == current.b, i == hover);
    }
    for (int i = 0; i < (int)items.size(); ++i) {
        if (i == hover && items[i].enabled) {
            SDL_Rect hl{x + 1, y + i * ITEM_H + 1, box.w - 2, ITEM_H - 2};
            SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            SDL_RenderFillRect(r, &hl);
        }
        const Uint8 fg = items[i].enabled ? 230 : 110;
        SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 255);
        drawText(r, items[i].label, x + PAD, y + i * ITEM_H + PAD);
        SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 170);
        drawText(r, items[i].shortcut, x + box.w - PAD - textWidth(items[i].shortcut), y + i * ITEM_H + PAD);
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

int MenuBar::rowCount() const {
    if (!isOpen()) return 0;
    return MENUS[open].count + (open == FILE_MENU && !recent.empty() ? 1 + (int)recent.size() : 0);
}

SDL_Rect MenuBar::box() const {
    if (!isOpen()) return SDL_Rect{0, 0, 0, 0};
    const Menu& m = MENUS[open];
    int labels = 0, shortcuts = 0;
    for (int i = 0; i < m.count; ++i) {
        labels = SDL_max(labels, textWidth(m.items[i].label));
        shortcuts = SDL_max(shortcuts, textWidth(m.items[i].shortcut));
    }
    if (rowCount() > m.count)
        for (const std::string& path : recent) {
            labels = SDL_max(labels, SDL_min(textWidth(nameOf(path).c_str()), NAME_MAX_W));
            shortcuts = SDL_max(shortcuts, SDL_min(textWidth(folderOf(path).c_str()), FOLDER_MAX_W));
        }
    return SDL_Rect{titleRect(open).x, MENU_BAR_H, labels + 30 + shortcuts + 2 * PAD,
                    rowCount() * ITEM_H};
}

int MenuBar::itemAt(int sx, int sy) const {
    SDL_Point p{sx, sy};
    SDL_Rect b = box();
    return SDL_PointInRect(&p, &b) ? (sy - b.y) / ITEM_H : -1;
}

MenuAction MenuBar::actionAt(int sx, int sy) const {
    int i = itemAt(sx, sy);
    if (i < 0) return MenuAction::None;
    if (i < MENUS[open].count) return MENUS[open].items[i].action;
    return recentAt(sx, sy) >= 0 ? MenuAction::OpenRecent : MenuAction::None;
}

int MenuBar::recentAt(int sx, int sy) const {
    int i = itemAt(sx, sy);
    return i >= 0 && i > MENUS[open].count ? i - MENUS[open].count - 1 : -1;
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
    const int items = MENUS[open].count;
    for (int i = 0; i < rowCount(); ++i) {
        std::string label, right;  // right: the shortcut, or a recent project's folder
        bool enabled = true;
        if (i < items) {
            const Item& item = MENUS[open].items[i];
            label = item.label;
            right = item.shortcut;
            enabled = item.action == MenuAction::Undo ? canUndo
                    : item.action == MenuAction::Redo ? canRedo : true;
        } else if (i == items) {
            label = "Recent Projects";
            enabled = false;  // a heading, under a separator line
            SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
            SDL_RenderDrawLine(r, b.x + 1, b.y + i * ITEM_H, b.x + b.w - 2, b.y + i * ITEM_H);
        } else {
            const std::string& path = recent[i - items - 1];
            label = shorten(nameOf(path), NAME_MAX_W, false);
            right = shorten(folderOf(path), FOLDER_MAX_W, true);
        }
        const int y = b.y + i * ITEM_H, textY = y + (ITEM_H - TEXT_H) / 2;
        if (i == hotItem && enabled) {
            SDL_Rect hl{b.x + 1, y + 1, b.w - 2, ITEM_H - 2};
            SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            SDL_RenderFillRect(r, &hl);
        }
        const Uint8 fg = enabled ? 230 : 110;
        SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 255);
        drawText(r, label.c_str(), b.x + PAD, textY);
        SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 170);
        drawText(r, right.c_str(), b.x + b.w - PAD - textWidth(right.c_str()), textY);
    }
    SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
    SDL_RenderDrawRect(r, &b);
}
