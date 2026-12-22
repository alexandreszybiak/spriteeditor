#include "dialogs.h"
#include "text.h"
#include "tileset.h"
#include <algorithm>
#include <cstdio>

// Shared look of the modal dialogs: dims the screen, then draws the box and its title bar.
static void drawDialogFrame(SDL_Renderer* r, int sw, int sh, const SDL_Rect& box,
                            const SDL_Rect& title, const char* caption) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 120);  // dim everything behind the dialog
    SDL_Rect screen{0, 0, sw, sh};
    SDL_RenderFillRect(r, &screen);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 90);
    SDL_Rect shadow{box.x + 4, box.y + 4, box.w, box.h};
    SDL_RenderFillRect(r, &shadow);
    SDL_SetRenderDrawColor(r, 44, 44, 52, 255);
    SDL_RenderFillRect(r, &box);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 50);
    SDL_RenderDrawRect(r, &box);
    SDL_SetRenderDrawColor(r, FRAME_COLOR.r, FRAME_COLOR.g, FRAME_COLOR.b, 255);
    SDL_RenderFillRect(r, &title);
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, caption, title.x + 8, title.y + (TITLE_H - TEXT_H) / 2);
}

// Dialog button. `primary` is the blue default action; a disabled button is greyed out.
static void drawButton(SDL_Renderer* r, const SDL_Rect& rc, const char* label,
                       bool primary, bool enabled, bool hot) {
    if (!enabled)     SDL_SetRenderDrawColor(r, 64, 64, 72, 255);
    else if (primary) SDL_SetRenderDrawColor(r, hot ? 84 : 58, hot ? 130 : 96, hot ? 214 : 168, 255);
    else              SDL_SetRenderDrawColor(r, hot ? 82 : 62, hot ? 82 : 62, hot ? 94 : 72, 255);
    SDL_RenderFillRect(r, &rc);
    if (enabled) SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    else         SDL_SetRenderDrawColor(r, 130, 130, 138, 255);
    drawText(r, label, rc.x + (rc.w - textWidth(label)) / 2,
             rc.y + (rc.h - TEXT_H) / 2);
}

// Number fields. `text` holds at most `maxDigits` digits; while `replace` is set its text is
// selected, so the next digit typed (or Backspace) replaces it.
static void typeDigits(char* text, int maxDigits, bool& replace, const char* s) {
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') continue;
        if (replace) { text[0] = '\0'; replace = false; }
        int len = (int)SDL_strlen(text);
        if (len < maxDigits) { text[len] = *s; text[len + 1] = '\0'; }
    }
}

static void eraseDigit(char* text, bool& replace) {
    size_t len = SDL_strlen(text);
    if (replace) text[0] = '\0';
    else if (len > 0) text[len - 1] = '\0';
    replace = false;
}

// A number field with its label on the left (at `labelX`) and its unit on the right.
static void drawField(SDL_Renderer* r, const SDL_Rect& f, int labelX, const char* label,
                      const char* unit, const char* text, bool focused, bool replace) {
    const int textH = TEXT_H, textW = textWidth(text);
    int ty = f.y + (f.h - textH) / 2;
    SDL_SetRenderDrawColor(r, 200, 200, 208, 255);
    drawText(r, label, labelX, ty);
    drawText(r, unit, f.x + f.w + 10, ty);

    SDL_SetRenderDrawColor(r, 24, 24, 30, 255);
    SDL_RenderFillRect(r, &f);
    int len = (int)SDL_strlen(text);
    if (focused && replace && len > 0) {  // selection highlight
        SDL_Rect sel{f.x + 6, ty - 3, textW + 4, textH + 6};
        SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
        SDL_RenderFillRect(r, &sel);
    }
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, text, f.x + 8, ty);
    if (focused && !replace && (SDL_GetTicks() / 500) % 2 == 0) {  // blinking caret
        SDL_Rect caret{f.x + 8 + textW + (len > 0 ? 1 : 0), ty - 2, 2, textH + 4};
        SDL_RenderFillRect(r, &caret);
    }
    SDL_Color b = focused ? FRAME_COLOR_ACTIVE : SDL_Color{90, 90, 100, 255};
    SDL_SetRenderDrawColor(r, b.r, b.g, b.b, 255);
    SDL_RenderDrawRect(r, &f);
    if (focused) {  // 2px border on the focused field
        SDL_Rect inner{f.x + 1, f.y + 1, f.w - 2, f.h - 2};
        SDL_RenderDrawRect(r, &inner);
    }
}

// The line under the fields: the resulting size, or what is wrong in red.
static void drawInfo(SDL_Renderer* r, const SDL_Rect& info, const char* msg, bool ok) {
    if (ok) SDL_SetRenderDrawColor(r, 160, 160, 170, 255);
    else    SDL_SetRenderDrawColor(r, 235, 100, 100, 255);
    drawText(r, msg, info.x, info.y + (info.h - TEXT_H) / 2);
}

// ---- NewTilesetDialog ----

NewTilesetDialog::Layout NewTilesetDialog::layout(int sw, int sh) {
    const int h = TITLE_H + PAD + FIELDS * ROW + INFO_H + PAD + BTN_H + PAD;
    Layout l;
    l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
    l.title = {l.box.x, l.box.y, W, TITLE_H};
    int y = l.box.y + TITLE_H + PAD;
    for (int i = 0; i < FIELDS; ++i)
        l.field[i] = {l.box.x + PAD + LABEL_W, y + i * ROW, FIELD_W, FIELD_H};
    l.info = {l.box.x + PAD, y + FIELDS * ROW, W - 2 * PAD, INFO_H};
    int by = l.box.y + h - PAD - BTN_H;
    l.button[CANCEL] = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
    l.button[CREATE] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
    return l;
}

void NewTilesetDialog::show(int worldX, int worldY) {
    open = true;
    wx = worldX; wy = worldY;
    focus = 0; replace = true; hover = NO_BUTTON;
    SDL_StartTextInput();  // typed characters arrive as SDL_TEXTINPUT, whatever the layout
}

void NewTilesetDialog::close() {
    open = false;
    SDL_StopTextInput();
}

bool NewTilesetDialog::check(char* msg, size_t n) const {
    for (int i = 0; i < FIELDS; ++i)
        if (value(i) < 1 || value(i) > MAX_VAL[i]) {
            std::snprintf(msg, n, "%s must be 1-%d", LABELS[i], MAX_VAL[i]);
            return false;
        }
    int pw = value(0) * value(1), ph = value(0) * value(2);
    if (pw > MAX_TILESET_PX || ph > MAX_TILESET_PX) {
        std::snprintf(msg, n, "%d x %d px - max %d", pw, ph, MAX_TILESET_PX);
        return false;
    }
    std::snprintf(msg, n, "Result %d x %d px", pw, ph);
    return true;
}

void NewTilesetDialog::onText(const char* s) {
    typeDigits(text[focus], MAX_DIGITS, replace, s);
}

NewTilesetDialog::Action NewTilesetDialog::onKey(SDL_Keycode key, Uint16 mod) {
    switch (key) {
    case SDLK_ESCAPE: return Action::Cancel;
    case SDLK_RETURN: case SDLK_KP_ENTER: return valid() ? Action::Create : Action::None;
    case SDLK_TAB:    focusField(focus + ((mod & KMOD_SHIFT) ? -1 : 1)); break;
    case SDLK_BACKSPACE: eraseDigit(text[focus], replace); break;
    case SDLK_UP: case SDLK_DOWN: {
        int v = SDL_clamp(value(focus) + (key == SDLK_UP ? 1 : -1), 1, MAX_VAL[focus]);
        std::snprintf(text[focus], sizeof text[focus], "%d", v);
        replace = true;
        break;
    }
    default: break;
    }
    return Action::None;
}

int NewTilesetDialog::buttonAt(int sx, int sy, int sw, int sh) const {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    for (int b : {CREATE, CANCEL})
        if (SDL_PointInRect(&p, &l.button[b])) return b;
    return NO_BUTTON;
}

NewTilesetDialog::Action NewTilesetDialog::onClick(int sx, int sy, int sw, int sh) {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    for (int i = 0; i < FIELDS; ++i) {
        // The label and unit next to a field are clickable too.
        SDL_Rect row{l.box.x, l.field[i].y, l.box.w, l.field[i].h};
        if (SDL_PointInRect(&p, &row)) { focusField(i); return Action::None; }
    }
    switch (buttonAt(sx, sy, sw, sh)) {
    case CREATE: return valid() ? Action::Create : Action::None;
    case CANCEL: return Action::Cancel;
    default:     return Action::None;  // clicks elsewhere are ignored: the dialog is modal
    }
}

void NewTilesetDialog::draw(SDL_Renderer* r, int sw, int sh) const {
    const Layout l = layout(sw, sh);
    drawDialogFrame(r, sw, sh, l.box, l.title, "New Tileset");

    for (int i = 0; i < FIELDS; ++i)
        drawField(r, l.field[i], l.box.x + PAD, LABELS[i], UNITS[i], text[i], i == focus, replace);

    char msg[64];
    bool ok = check(msg, sizeof msg);
    drawInfo(r, l.info, msg, ok);

    drawButton(r, l.button[CREATE], "Create", true, ok, hover == CREATE);
    drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
}

// ---- NewTileMapDialog ----

NewTileMapDialog::Layout NewTileMapDialog::layout(int sw, int sh) const {
    const int sizeH = viewer ? 0 : PAD + FIELDS * FIELD_ROW + INFO_H;  // the size fields
    const int h = TITLE_H + PAD + LABEL_H + VISIBLE * ROW_H + sizeH + PAD + BTN_H + PAD;
    Layout l;
    l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
    l.title = {l.box.x, l.box.y, W, TITLE_H};
    l.label = {l.box.x + PAD, l.box.y + TITLE_H + PAD, W - 2 * PAD, LABEL_H};
    l.list  = {l.label.x, l.label.y + LABEL_H, W - 2 * PAD, VISIBLE * ROW_H};
    int y = l.list.y + l.list.h + PAD;
    for (int i = 0; i < FIELDS; ++i)
        l.field[i] = {l.box.x + PAD + LABEL_W, y + i * FIELD_ROW, FIELD_W, FIELD_H};
    l.info = {l.box.x + PAD, y + FIELDS * FIELD_ROW, W - 2 * PAD, INFO_H};
    int by = l.box.y + h - PAD - BTN_H;
    l.button[CANCEL] = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
    l.button[CREATE] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
    return l;
}

void NewTileMapDialog::show(int worldX, int worldY, const std::vector<Tileset>& sets,
                            bool forViewer) {
    open = true;
    viewer = forViewer;
    wx = worldX; wy = worldY;
    hover = NO_BUTTON;
    entries.clear();
    for (const Tileset& t : sets)
        if (t.paintable()) entries.push_back({t.id, t.tile, t.w / t.tile, t.h / t.tile, t.name});
    std::sort(entries.begin(), entries.end(),
              [](const Entry& a, const Entry& b) { return a.id < b.id; });
    // Preselect the tileset picked last time, otherwise the newest one.
    selected = (int)entries.size() - 1;
    for (int i = 0; i < (int)entries.size(); ++i)
        if (entries[i].id == lastId) selected = i;
    scroll = 0;
    reveal();
    if (!viewer) {  // the size fields take typed digits
        focusField(0);
        SDL_StartTextInput();
    }
}

void NewTileMapDialog::close() {
    open = false;
    SDL_StopTextInput();
}

bool NewTileMapDialog::check(char* msg, size_t n) const {
    msg[0] = '\0';
    if (selected < 0) return false;  // the list says why
    if (viewer) return true;
    for (int i = 0; i < FIELDS; ++i)
        if (value(i) < 1 || value(i) > MAX_TILES) {
            std::snprintf(msg, n, "%s must be 1-%d", LABELS[i], MAX_TILES);
            return false;
        }
    int tile = entries[selected].tile;
    std::snprintf(msg, n, "Result %d x %d px", value(0) * tile, value(1) * tile);
    return true;
}

void NewTileMapDialog::onText(const char* s) {
    if (!viewer) typeDigits(text[focus], MAX_DIGITS, replace, s);
}

void NewTileMapDialog::reveal() {
    if (selected < 0) return;
    if (selected < scroll) scroll = selected;
    else if (selected >= scroll + VISIBLE) scroll = selected - VISIBLE + 1;
}

void NewTileMapDialog::select(int i) {
    if (entries.empty()) return;
    selected = SDL_clamp(i, 0, (int)entries.size() - 1);
    reveal();
}

void NewTileMapDialog::scrollBy(int rows) {
    scroll = SDL_clamp(scroll + rows, 0, SDL_max(0, (int)entries.size() - VISIBLE));
}

NewTileMapDialog::Action NewTileMapDialog::confirm() {
    if (!valid()) return Action::None;
    lastId = entries[selected].id;
    return Action::Create;
}

NewTileMapDialog::Action NewTileMapDialog::onKey(SDL_Keycode key, Uint16 mod) {
    switch (key) {
    case SDLK_ESCAPE:   return Action::Cancel;
    case SDLK_RETURN: case SDLK_KP_ENTER: return confirm();
    case SDLK_TAB:
        if (!viewer) focusField(focus + ((mod & KMOD_SHIFT) ? -1 : 1));
        break;
    case SDLK_BACKSPACE:
        if (!viewer) eraseDigit(text[focus], replace);
        break;
    case SDLK_UP:       select(selected - 1); break;
    case SDLK_DOWN:     select(selected + 1); break;
    case SDLK_PAGEUP:   select(selected - VISIBLE); break;
    case SDLK_PAGEDOWN: select(selected + VISIBLE); break;
    case SDLK_HOME:     select(0); break;
    case SDLK_END:      select((int)entries.size() - 1); break;
    default: break;
    }
    return Action::None;
}

int NewTileMapDialog::rowAt(int sx, int sy, int sw, int sh) const {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    if (!SDL_PointInRect(&p, &l.list)) return -1;
    int i = scroll + (sy - l.list.y) / ROW_H;
    return i < (int)entries.size() ? i : -1;
}

int NewTileMapDialog::buttonAt(int sx, int sy, int sw, int sh) const {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    for (int b : {CREATE, CANCEL})
        if (SDL_PointInRect(&p, &l.button[b])) return b;
    return NO_BUTTON;
}

NewTileMapDialog::Action NewTileMapDialog::onClick(int sx, int sy, int sw, int sh, int clicks) {
    int row = rowAt(sx, sy, sw, sh);
    if (row >= 0) {
        select(row);
        return clicks >= 2 ? confirm() : Action::None;
    }
    if (!viewer) {
        Layout l = layout(sw, sh);
        SDL_Point p{sx, sy};
        for (int i = 0; i < FIELDS; ++i) {
            // The label and unit next to a field are clickable too.
            SDL_Rect fieldRow{l.box.x, l.field[i].y, l.box.w, l.field[i].h};
            if (SDL_PointInRect(&p, &fieldRow)) { focusField(i); return Action::None; }
        }
    }
    switch (buttonAt(sx, sy, sw, sh)) {
    case CREATE: return confirm();
    case CANCEL: return Action::Cancel;
    default:     return Action::None;  // clicks elsewhere are ignored: the dialog is modal
    }
}

void NewTileMapDialog::draw(SDL_Renderer* r, int sw, int sh) const {
    const Layout l = layout(sw, sh);
    const int textH = TEXT_H;
    drawDialogFrame(r, sw, sh, l.box, l.title, viewer ? "New AnimationViewer" : "New TileMap");

    SDL_SetRenderDrawColor(r, 200, 200, 208, 255);
    drawText(r, "Tileset to use", l.label.x, l.label.y + (LABEL_H - 8 - textH) / 2);

    SDL_SetRenderDrawColor(r, 24, 24, 30, 255);
    SDL_RenderFillRect(r, &l.list);
    const int n = (int)entries.size();
    if (n == 0) {
        const char* msg = "No tilesets - add one first";
        SDL_SetRenderDrawColor(r, 235, 100, 100, 255);
        drawText(r, msg, l.list.x + (l.list.w - textWidth(msg)) / 2,
                 l.list.y + (l.list.h - textH) / 2);
    }
    const bool scrollbar = n > VISIBLE;
    const int rowW = l.list.w - (scrollbar ? SCROLLBAR_W + 2 : 0);
    for (int i = scroll; i < SDL_min(n, scroll + VISIBLE); ++i) {
        SDL_Rect row{l.list.x, l.list.y + (i - scroll) * ROW_H, rowW, ROW_H};
        if (i == selected) {
            SDL_Rect hl{row.x + 1, row.y + 1, row.w - 2, row.h - 2};
            SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
            SDL_RenderFillRect(r, &hl);
        }
        const Entry& e = entries[i];
        char info[32];
        std::snprintf(info, sizeof info, "%dpx  %dx%d", e.tile, e.cols, e.rows);
        int ty = row.y + (ROW_H - textH) / 2;
        SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
        drawText(r, e.name.c_str(), row.x + 8, ty);
        if (i == selected) SDL_SetRenderDrawColor(r, 215, 225, 245, 255);
        else               SDL_SetRenderDrawColor(r, 150, 150, 160, 255);
        drawText(r, info, row.x + row.w - 8 - textWidth(info), ty);
    }
    if (scrollbar) {
        SDL_Rect thumb{l.list.x + l.list.w - SCROLLBAR_W - 1, l.list.y + l.list.h * scroll / n,
                       SCROLLBAR_W, SDL_max(8, l.list.h * VISIBLE / n)};
        SDL_SetRenderDrawColor(r, 110, 110, 122, 255);
        SDL_RenderFillRect(r, &thumb);
    }
    SDL_SetRenderDrawColor(r, 90, 90, 100, 255);
    SDL_RenderDrawRect(r, &l.list);

    char msg[64];
    bool ok = check(msg, sizeof msg);
    if (!viewer) {
        for (int i = 0; i < FIELDS; ++i)
            drawField(r, l.field[i], l.box.x + PAD, LABELS[i], "cells", text[i], i == focus, replace);
        drawInfo(r, l.info, msg, ok);
    }

    drawButton(r, l.button[CREATE], "Create", true, ok, hover == CREATE);
    drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
}

// ---- DeleteDialog ----

DeleteDialog::Layout DeleteDialog::layout(int sw, int sh) {
    const int h = TITLE_H + PAD + 2 * LINE_H + PAD + BTN_H + PAD;
    Layout l;
    l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
    l.title = {l.box.x, l.box.y, W, TITLE_H};
    for (int i = 0; i < 2; ++i)
        l.line[i] = {l.box.x + PAD, l.box.y + TITLE_H + PAD + i * LINE_H, W - 2 * PAD, LINE_H};
    int by = l.box.y + h - PAD - BTN_H;
    l.button[CANCEL]  = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
    l.button[CONFIRM] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
    return l;
}

void DeleteDialog::show(const std::vector<Tileset>& sets, int index) {
    open = true;
    hover = NO_BUTTON;
    map = sets[index].isMap();
    id = sets[index].id;
    name = sets[index].name;
    maps = viewers = 0;
    if (!map)
        for (const Tileset& t : sets)
            if (!t.paintable() && t.tilesetId == id) ++(t.isMap() ? maps : viewers);
}

DeleteDialog::Action DeleteDialog::onKey(SDL_Keycode key) {
    switch (key) {
    case SDLK_ESCAPE: return Action::Cancel;
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_DELETE: return Action::Delete;
    default:          return Action::None;
    }
}

int DeleteDialog::buttonAt(int sx, int sy, int sw, int sh) const {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    for (int b : {CONFIRM, CANCEL})
        if (SDL_PointInRect(&p, &l.button[b])) return b;
    return NO_BUTTON;
}

DeleteDialog::Action DeleteDialog::onClick(int sx, int sy, int sw, int sh) {
    switch (buttonAt(sx, sy, sw, sh)) {
    case CONFIRM: return Action::Delete;
    case CANCEL:  return Action::Cancel;
    default:      return Action::None;  // clicks elsewhere are ignored: the dialog is modal
    }
}

void DeleteDialog::draw(SDL_Renderer* r, int sw, int sh) const {
    const Layout l = layout(sw, sh);
    const int textH = TEXT_H;
    drawDialogFrame(r, sw, sh, l.box, l.title, map ? "Delete TileMap" : "Delete Tileset");

    std::string first = "Delete " + name;
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, first.c_str(), l.line[0].x, l.line[0].y + (LINE_H - textH) / 2);

    // The windows that go with a tileset, in red when there are any.
    char also[64];
    if (map)
        std::snprintf(also, sizeof also, "The tileset it uses is kept");
    else if (maps == 0 && viewers == 0)
        std::snprintf(also, sizeof also, "No tilemap or viewer uses it");
    else if (viewers == 0)
        std::snprintf(also, sizeof also, "Also deletes %d tilemap%s", maps, maps > 1 ? "s" : "");
    else if (maps == 0)
        std::snprintf(also, sizeof also, "Also deletes %d viewer%s", viewers, viewers > 1 ? "s" : "");
    else
        std::snprintf(also, sizeof also, "Also deletes %d tilemap%s and %d viewer%s",
                      maps, maps > 1 ? "s" : "", viewers, viewers > 1 ? "s" : "");
    if (maps || viewers) SDL_SetRenderDrawColor(r, 235, 100, 100, 255);
    else                 SDL_SetRenderDrawColor(r, 160, 160, 170, 255);
    drawText(r, also, l.line[1].x, l.line[1].y + (LINE_H - textH) / 2);

    drawButton(r, l.button[CONFIRM], "Delete", true, true, hover == CONFIRM);
    drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
}

// ---- ResizeDialog ----

ResizeDialog::Layout ResizeDialog::layout(int sw, int sh) {
    const int h = TITLE_H + PAD + 3 * LINE_H + PAD + BTN_H + PAD;
    Layout l;
    l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
    l.title = {l.box.x, l.box.y, W, TITLE_H};
    for (int i = 0; i < 3; ++i)
        l.line[i] = {l.box.x + PAD, l.box.y + TITLE_H + PAD + i * LINE_H, W - 2 * PAD, LINE_H};
    int by = l.box.y + h - PAD - BTN_H;
    l.button[CANCEL]  = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
    l.button[CONFIRM] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
    return l;
}

void ResizeDialog::show(const Tileset& t, int newX, int newY, int newCols, int newRows,
                        int tiles, int cells) {
    open = true;
    hover = NO_BUTTON;
    map = t.isMap();
    id = t.id;
    name = t.name;
    oldCols = t.cols(); oldRows = t.rows();
    x = newX; y = newY; cols = newCols; rows = newRows;
    lostTiles = tiles; lostCells = cells;
}

ResizeDialog::Action ResizeDialog::onKey(SDL_Keycode key) {
    switch (key) {
    case SDLK_ESCAPE: return Action::Cancel;
    case SDLK_RETURN: case SDLK_KP_ENTER: return Action::Resize;
    default:          return Action::None;
    }
}

int ResizeDialog::buttonAt(int sx, int sy, int sw, int sh) const {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    for (int b : {CONFIRM, CANCEL})
        if (SDL_PointInRect(&p, &l.button[b])) return b;
    return NO_BUTTON;
}

ResizeDialog::Action ResizeDialog::onClick(int sx, int sy, int sw, int sh) {
    switch (buttonAt(sx, sy, sw, sh)) {
    case CONFIRM: return Action::Resize;
    case CANCEL:  return Action::Cancel;
    default:      return Action::None;  // clicks elsewhere are ignored: the dialog is modal
    }
}

void ResizeDialog::draw(SDL_Renderer* r, int sw, int sh) const {
    const Layout l = layout(sw, sh);
    drawDialogFrame(r, sw, sh, l.box, l.title, map ? "Resize TileMap" : "Resize Tileset");

    char line[3][96];
    std::snprintf(line[0], sizeof line[0], "Resize %s from %d x %d to %d x %d %s", name.c_str(),
                  oldCols, oldRows, cols, rows, map ? "cells" : "tiles");
    // What is lost, in red; what is not, in grey.
    bool lost[3] = {false, lostTiles > 0, lostCells > 0};
    if (map)
        std::snprintf(line[1], sizeof line[1], "Clears %d cell%s that show a tile",
                      lostTiles, lostTiles > 1 ? "s" : "");
    else if (lostTiles > 0)
        std::snprintf(line[1], sizeof line[1], "Crops %d tile%s that have pixels",
                      lostTiles, lostTiles > 1 ? "s" : "");
    else
        std::snprintf(line[1], sizeof line[1], "The cropped tiles are empty");
    if (map)
        std::snprintf(line[2], sizeof line[2], "This cannot be undone");
    else if (lostCells > 0)
        std::snprintf(line[2], sizeof line[2], "Empties %d tilemap cell%s / viewer frame%s showing them",
                      lostCells, lostCells > 1 ? "s" : "", lostCells > 1 ? "s" : "");
    else
        std::snprintf(line[2], sizeof line[2], "No tilemap or viewer shows the cropped tiles");
    for (int i = 0; i < 3; ++i) {
        if (i == 0)       SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
        else if (lost[i]) SDL_SetRenderDrawColor(r, 235, 100, 100, 255);
        else              SDL_SetRenderDrawColor(r, 160, 160, 170, 255);
        drawText(r, line[i], l.line[i].x, l.line[i].y + (LINE_H - TEXT_H) / 2);
    }

    drawButton(r, l.button[CONFIRM], "Resize", true, true, hover == CONFIRM);
    drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
}

// ---- QuitDialog ----

QuitDialog::Layout QuitDialog::layout(int sw, int sh) {
    const int h = TITLE_H + PAD + 2 * LINE_H + PAD + BTN_H + PAD;
    Layout l;
    l.box   = {(sw - W) / 2, (sh - h) / 2, W, h};
    l.title = {l.box.x, l.box.y, W, TITLE_H};
    for (int i = 0; i < 2; ++i)
        l.line[i] = {l.box.x + PAD, l.box.y + TITLE_H + PAD + i * LINE_H, W - 2 * PAD, LINE_H};
    int by = l.box.y + h - PAD - BTN_H;
    l.button[CANCEL]  = {l.box.x + W - PAD - BTN_W, by, BTN_W, BTN_H};
    l.button[DISCARD] = {l.button[CANCEL].x - 10 - BTN_W, by, BTN_W, BTN_H};
    l.button[SAVE]    = {l.button[DISCARD].x - 10 - BTN_W, by, BTN_W, BTN_H};
    return l;
}

QuitDialog::Action QuitDialog::onKey(SDL_Keycode key) {
    switch (key) {
    case SDLK_ESCAPE: return Action::Cancel;
    case SDLK_RETURN: case SDLK_KP_ENTER: return Action::Save;
    default:          return Action::None;
    }
}

int QuitDialog::buttonAt(int sx, int sy, int sw, int sh) const {
    Layout l = layout(sw, sh);
    SDL_Point p{sx, sy};
    for (int b : {SAVE, DISCARD, CANCEL})
        if (SDL_PointInRect(&p, &l.button[b])) return b;
    return NO_BUTTON;
}

QuitDialog::Action QuitDialog::onClick(int sx, int sy, int sw, int sh) {
    switch (buttonAt(sx, sy, sw, sh)) {
    case SAVE:    return Action::Save;
    case DISCARD: return Action::Discard;
    case CANCEL:  return Action::Cancel;
    default:      return Action::None;  // clicks elsewhere are ignored: the dialog is modal
    }
}

void QuitDialog::draw(SDL_Renderer* r, int sw, int sh) const {
    const Layout l = layout(sw, sh);
    const int textH = TEXT_H;
    const char* title = reason == Reason::New ? "New Project"
                      : reason == Reason::Open ? "Open Project" : "Quit";
    const char* text = reason == Reason::New ? "Save changes before starting a new project"
                     : reason == Reason::Open ? "Save changes before opening another project"
                     : "Save changes before quitting";
    drawDialogFrame(r, sw, sh, l.box, l.title, title);

    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, text, l.line[0].x, l.line[0].y + (LINE_H - textH) / 2);
    SDL_SetRenderDrawColor(r, 160, 160, 170, 255);
    drawText(r, "Unsaved changes are lost otherwise", l.line[1].x,
             l.line[1].y + (LINE_H - textH) / 2);

    drawButton(r, l.button[SAVE], "Save", true, true, hover == SAVE);
    drawButton(r, l.button[DISCARD], "Discard", false, true, hover == DISCARD);
    drawButton(r, l.button[CANCEL], "Cancel", false, true, hover == CANCEL);
}
