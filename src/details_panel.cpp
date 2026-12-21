#include "details_panel.h"
#include "text.h"
#include <string>

SDL_Rect DetailsPanel::button(int i, int sw, int sh) {
    SDL_Rect a = area(sw, sh);
    return SDL_Rect{a.x + PAD + i * (BTN + BTN_GAP), a.y + HEADER_H + (BAR_H - BTN) / 2, BTN, BTN};
}

int DetailsPanel::buttonAt(int sx, int sy, int sw, int sh) {
    SDL_Point p{sx, sy};
    for (int i = 0; i < BUTTON_COUNT; ++i) {
        SDL_Rect b = button(i, sw, sh);
        if (SDL_PointInRect(&p, &b)) return i;
    }
    return -1;
}

SDL_Rect DetailsPanel::strip(int sw, int sh) {
    SDL_Rect a = area(sw, sh);
    // 2 px around the thumbnails, for the current frame's outline.
    return SDL_Rect{a.x + PAD - 2, a.y + HEADER_H + BAR_H - 2, SDL_max(0, a.w - 2 * PAD + 4),
                    THUMB + LABEL_H + 4};
}

SDL_Rect DetailsPanel::thumb(int frame, int sw, int sh) const {
    SDL_Rect s = strip(sw, sh);
    return SDL_Rect{s.x + 2 + frame * (THUMB + THUMB_GAP) - scroll, s.y + 2, THUMB, THUMB};
}

SDL_Rect DetailsPanel::label(int frame, int sw, int sh) const {
    SDL_Rect t = thumb(frame, sw, sh);
    return SDL_Rect{t.x, t.y + THUMB + 2, THUMB, LABEL_H - 2};
}

int DetailsPanel::frameAt(int sx, int sy, int sw, int sh, int count, bool& onLabel) const {
    SDL_Point p{sx, sy};
    SDL_Rect s = strip(sw, sh);
    if (!SDL_PointInRect(&p, &s)) return -1;  // thumbnails scrolled out of the strip are hidden
    for (int k = 0; k < count; ++k) {
        SDL_Rect t = thumb(k, sw, sh), l = label(k, sw, sh);
        if (SDL_PointInRect(&p, &t)) { onLabel = false; return k; }
        if (SDL_PointInRect(&p, &l)) { onLabel = true; return k; }
    }
    return -1;
}

void DetailsPanel::clampScroll(int sw, int count) {
    int content = count * (THUMB + THUMB_GAP) - THUMB_GAP + 4;
    int view = strip(sw, 0).w;
    scroll = SDL_max(0, SDL_min(scroll, content - view));
}

void DetailsPanel::scrollBy(int px, int sw, int count) {
    scroll += px;
    clampScroll(sw, count);
}

void DetailsPanel::scrollTo(int frame, int sw, int count) {
    int view = strip(sw, 0).w;
    int x = frame * (THUMB + THUMB_GAP);
    if (x < scroll) scroll = x;
    else if (x + THUMB + 4 > scroll + view) scroll = x + THUMB + 4 - view;
    clampScroll(sw, count);
}

int DetailsPanel::editValue(const Tileset* src) const {
    if (editText.empty()) return Tileset::EMPTY_TILE;
    int v = std::stoi(editText);  // at most MAX_DIGITS digits: no overflow
    if (src && src->tileCount() > 0) v = SDL_min(v, src->tileCount() - 1);
    return v;
}

void DetailsPanel::beginEdit(std::vector<Tileset>& sets, int index, int frame) {
    Tileset& v = sets[index];
    if (!v.isViewer() || frame < 0 || frame >= (int)v.frames.size()) return;
    editing = WindowRef{v.kind, v.id};
    editFrame = frame;
    int tile = v.frames[frame];
    editText = tile < 0 ? std::string() : std::to_string(tile);
    SDL_StartTextInput();  // typed characters arrive as SDL_TEXTINPUT, whatever the layout
}

void DetailsPanel::endEdit(std::vector<Tileset>& sets, bool keep) {
    int i = findWindow(sets, editing);
    if (keep && i >= 0 && editFrame >= 0 && editFrame < (int)sets[i].frames.size())
        sets[i].frames[editFrame] = editValue(findTileset(sets, sets[i].tilesetId));
    editing = WindowRef{};
    editFrame = -1;
    editText.clear();
    SDL_StopTextInput();
}

void DetailsPanel::editNext(std::vector<Tileset>& sets, int dir) {
    int i = findWindow(sets, editing);
    int frame = editFrame;
    endEdit(sets, true);
    if (i < 0) return;
    Tileset& v = sets[i];
    const int n = (int)v.frames.size();
    frame = ((frame + dir) % n + n) % n;
    v.playing = false;
    v.frame = frame;
    beginEdit(sets, i, frame);
}

void DetailsPanel::stepValue(const std::vector<Tileset>& sets, int delta) {
    int i = findWindow(sets, editing);
    const Tileset* src = i >= 0 ? findTileset(sets, sets[i].tilesetId) : nullptr;
    int v = editValue(src) + delta;
    int last = src ? src->tileCount() - 1 : 99999;
    v = SDL_max(Tileset::EMPTY_TILE, SDL_min(v, last));
    editText = v < 0 ? std::string() : std::to_string(v);
}

void DetailsPanel::onText(const char* s) {
    for (; *s; ++s)
        if (*s >= '0' && *s <= '9' && (int)editText.size() < MAX_DIGITS) {
            if (editText == "0") editText.clear();  // no leading zeros
            editText += *s;
        }
}

void DetailsPanel::onBackspace() {
    if (!editText.empty()) editText.pop_back();
}

// Viewer button icons, drawn as filled shapes so they stay centered whatever the font.
static void drawIcon(SDL_Renderer* r, int i, const SDL_Rect& btn) {
    int cx = btn.x + btn.w / 2, cy = btn.y + btn.h / 2;
    if (i == DetailsPanel::ADD) {
        const int arm = 6, thick = 2;
        SDL_Rect plus[2] = {
            {cx - arm, cy - thick / 2, 2 * arm, thick},
            {cx - thick / 2, cy - arm, thick, 2 * arm},
        };
        SDL_RenderFillRects(r, plus, 2);
        return;
    }
    if (i == DetailsPanel::STOP) {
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
    if (i == DetailsPanel::PLAY) { triangle(cx + 4, +1, 7); return; }
    // PREV: |<, NEXT: >|
    const int dir = i == DetailsPanel::PREV ? -1 : +1;
    triangle(cx + dir * 2, dir, 5);
    SDL_Rect bar{i == DetailsPanel::PREV ? cx - 5 : cx + 3, cy - 5, 2, 11};
    SDL_RenderFillRect(r, &bar);
}

static const char* kindName(const Tileset& t) {
    return t.paintable() ? "TILESET" : t.isMap() ? "TILEMAP" : "ANIMATION VIEWER";
}

void DetailsPanel::draw(SDL_Renderer* r, int sw, int sh, const std::vector<Tileset>& sets,
                        int selected, int mx, int my, bool hover) {
    const SDL_Rect a = area(sw, sh);
    if (a.w <= 0) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
    SDL_RenderFillRect(r, &a);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
    SDL_RenderDrawLine(r, a.x, a.y, a.x + a.w - 1, a.y);
    SDL_RenderSetClipRect(r, &a);

    const int textY = a.y + PAD;
    if (selected < 0 || selected >= (int)sets.size()) {
        SDL_SetRenderDrawColor(r, 160, 160, 172, 255);
        drawText(r, "DETAILS", a.x + PAD, textY);
        SDL_SetRenderDrawColor(r, 110, 110, 122, 255);
        drawText(r, "NO LAYER SELECTED", a.x + PAD, textY + HEADER_H);
        SDL_RenderSetClipRect(r, nullptr);
        shown = WindowRef{};
        return;
    }

    const Tileset& t = sets[selected];
    const Tileset* src = t.paintable() ? nullptr : findTileset(sets, t.tilesetId);
    const std::string srcName = src ? src->name : std::string("No tileset");

    // Header: kind chip, name, kind.
    SDL_Color kc = t.paintable() ? FRAME_COLOR_ACTIVE
                 : t.isMap()     ? MAP_FRAME_COLOR_ACTIVE : ANIM_FRAME_COLOR_ACTIVE;
    SDL_Rect chip{a.x + PAD, textY, TEXT_H, TEXT_H};
    SDL_SetRenderDrawColor(r, kc.r, kc.g, kc.b, 255);
    SDL_RenderFillRect(r, &chip);
    int x = chip.x + TEXT_H + PAD;
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, t.name.c_str(), x, textY);
    x += textWidth(t.name.c_str()) + 2 * PAD;
    SDL_SetRenderDrawColor(r, 160, 160, 172, 255);
    drawText(r, kindName(t), x, textY);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);
    SDL_RenderDrawLine(r, a.x, a.y + HEADER_H - 1, a.x + a.w - 1, a.y + HEADER_H - 1);

    if (!t.isViewer()) {
        // Detail lines: size, tile size, position, and for a tilemap its tileset and cells used.
        std::vector<std::string> lines;
        const char* unit = t.isMap() ? "cells" : "tiles";
        lines.push_back("Size: " + std::to_string(t.cols()) + " x " + std::to_string(t.rows()) +
                        " " + unit + " (" + std::to_string(t.w) + " x " + std::to_string(t.h) +
                        " px)");
        lines.push_back("Tile size: " + std::to_string(t.tile) + " px");
        lines.push_back("Position: " + std::to_string(t.x) + ", " + std::to_string(t.y));
        if (t.isMap()) {
            int used = 0;
            for (int index : t.tiles) used += index >= 0;
            lines.push_back("Tileset: " + srcName);
            lines.push_back("Cells used: " + std::to_string(used) + " / " +
                            std::to_string(t.tiles.size()));
        }
        SDL_SetRenderDrawColor(r, 210, 210, 218, 255);
        for (size_t k = 0; k < lines.size(); ++k)
            drawText(r, lines[k].c_str(), a.x + PAD, a.y + HEADER_H + PAD + (int)k * LINE_H);
        SDL_RenderSetClipRect(r, nullptr);
        shown = WindowRef{};
        return;
    }

    // AnimationViewer. Follow its current frame when it changes (playing, stepping, clicking).
    const int n = (int)t.frames.size();
    if (!(shown.kind == t.kind && shown.id == t.id) || shownFrame != t.frame) {
        shown = WindowRef{t.kind, t.id};
        shownFrame = t.frame;
        scrollTo(t.frame, sw, n);
    }
    clampScroll(sw, n);  // the screen or the frames may have changed

    // Buttons, then the frame counter and what it uses (or, while editing, how to type).
    SDL_Point mouse{mx, my};
    const int hoverButton = hover ? buttonAt(mx, my, sw, sh) : -1;
    for (int i = 0; i < BUTTON_COUNT; ++i) {
        SDL_Rect btn = button(i, sw, sh);
        if (i == PLAY && t.playing) {  // lit while the animation plays
            SDL_SetRenderDrawColor(r, 0, 0, 0, i == hoverButton ? 70 : 110);
            SDL_RenderFillRect(r, &btn);
        } else if (i == hoverButton) {
            SDL_SetRenderDrawColor(r, 255, 255, 255, 40);
            SDL_RenderFillRect(r, &btn);
        }
        SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
        drawIcon(r, i, btn);
    }
    SDL_Rect lastBtn = button(BUTTON_COUNT - 1, sw, sh);
    x = lastBtn.x + lastBtn.w + 2 * PAD;
    const int barTextY = lastBtn.y + (BTN - TEXT_H) / 2;
    std::string counter = "Frame " + std::to_string(t.frame + 1) + " / " + std::to_string(n);
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, counter.c_str(), x, barTextY);
    x += textWidth(counter.c_str()) + 3 * PAD;
    std::string info;
    if (editing && editing.kind == t.kind && editing.id == t.id) {
        info = src && src->tileCount() > 0
             ? "Tile 0 - " + std::to_string(src->tileCount() - 1) + ", blank: empty"
             : std::string("Blank: empty");
        info += "    Enter: save   Tab: next   Up/Down: +-1   Esc: cancel";
        SDL_SetRenderDrawColor(r, TILE_PICK_COLOR.r, TILE_PICK_COLOR.g, TILE_PICK_COLOR.b, 255);
    } else {
        info = "Tileset: " + srcName + "    Click an index to edit it";
        SDL_SetRenderDrawColor(r, 160, 160, 172, 255);
    }
    drawText(r, info.c_str(), x, barTextY);

    // Frame thumbnails, each with its tile index under it.
    SDL_Rect s = strip(sw, sh);
    SDL_Rect clip;
    if (!SDL_IntersectRect(&s, &a, &clip)) { SDL_RenderSetClipRect(r, nullptr); return; }
    SDL_RenderSetClipRect(r, &clip);
    const bool editingThis = editing && editing.kind == t.kind && editing.id == t.id;
    const bool srcOk = src && src->tile == t.tile;
    for (int k = 0; k < n; ++k) {
        SDL_Rect th = thumb(k, sw, sh);
        if (th.x + th.w < s.x) continue;
        if (th.x >= s.x + s.w) break;
        const bool editingK = editingThis && k == editFrame;
        int index = editingK ? editValue(src) : t.frames[k];
        SDL_SetRenderDrawColor(r, 64, 64, 72, 255);  // behind transparent pixels
        SDL_RenderFillRect(r, &th);
        if (srcOk && index >= 0 && index < src->tileCount()) {
            SDL_Rect srcRect = src->tileRect(index);
            SDL_RenderCopy(r, src->tex, &srcRect, &th);
        } else {  // empty frame: a diagonal cross-out
            SDL_SetRenderDrawColor(r, 110, 110, 122, 255);
            SDL_RenderDrawLine(r, th.x + 6, th.y + th.h - 7, th.x + th.w - 7, th.y + 6);
        }
        SDL_Rect l = label(k, sw, sh);
        const bool hot = hover && (SDL_PointInRect(&mouse, &th) || SDL_PointInRect(&mouse, &l));
        SDL_Color border = k == t.frame ? SELECT_COLOR
                         : hot ? SDL_Color{240, 240, 245, 255} : SDL_Color{96, 96, 108, 255};
        SDL_SetRenderDrawColor(r, border.r, border.g, border.b, 255);
        for (int ring = 0; ring < (k == t.frame ? 2 : 1); ++ring) {
            SDL_Rect rc{th.x - 1 - ring, th.y - 1 - ring, th.w + 2 + 2 * ring, th.h + 2 + 2 * ring};
            SDL_RenderDrawRect(r, &rc);
        }

        const int ly = l.y + (l.h - TEXT_H) / 2;
        if (editingK) {
            SDL_SetRenderDrawColor(r, 24, 24, 30, 255);
            SDL_RenderFillRect(r, &l);
            SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
            SDL_RenderDrawRect(r, &l);
            int tw = editText.empty() ? 0 : textWidth(editText.c_str());
            int tx = l.x + (l.w - tw) / 2;
            drawText(r, editText.c_str(), tx, ly);
            if (SDL_GetTicks() / 500 % 2 == 0) {  // blinking caret after the text
                SDL_Rect caret{tx + tw + 1, ly - 2, 2, TEXT_H + 4};
                SDL_RenderFillRect(r, &caret);
            }
        } else {
            std::string text = index < 0 ? std::string("-") : std::to_string(index);
            if (hot) {
                SDL_SetRenderDrawColor(r, 255, 255, 255, 30);
                SDL_RenderFillRect(r, &l);
            }
            if (k == t.frame) SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
            else              SDL_SetRenderDrawColor(r, 170, 170, 182, 255);
            drawText(r, text.c_str(), l.x + (l.w - textWidth(text.c_str())) / 2, ly);
        }
    }
    SDL_RenderSetClipRect(r, nullptr);
}
