#include "layers_panel.h"
#include "text.h"
#include "toolbox.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

int LayersPanel::gapAt(int sy, int count) const {
    float pos = (sy - LIST_Y) / (float)ROW_H + scroll;
    return SDL_max(0, SDL_min(count, (int)std::floor(pos + 0.5f)));
}

void LayersPanel::dragTo(int sy) {
    if (pressed >= 0 && !reordering && std::abs(sy - pressY) > DRAG_THRESHOLD) reordering = true;
}

bool LayersPanel::release(std::vector<Tileset>& sets, int sy) {
    const int count = (int)sets.size();
    const int from = pressed;
    const bool drop = reordering && from >= 0 && from < count;
    cancelPress();
    if (!drop) return false;
    // Work in rows (front to back), then turn the row back into an index (back to front).
    int row = count - 1 - from;
    int gap = gapAt(sy, count);
    if (gap == row || gap == row + 1) return false;  // dropped next to itself
    int newRow = gap > row ? gap - 1 : gap;
    int to = count - 1 - newRow;
    if (to > from) std::rotate(sets.begin() + from, sets.begin() + from + 1, sets.begin() + to + 1);
    else           std::rotate(sets.begin() + to, sets.begin() + from, sets.begin() + from + 1);
    return true;
}

int LayersPanel::layerAt(int sx, int sy, int sw, int sh, int count) const {
    if (!contains(sx, sw) || sy < LIST_Y || sy >= sh) return -1;
    int row = (sy - LIST_Y) / ROW_H + scroll;
    return row < count ? count - 1 - row : -1;
}

void LayersPanel::clampScroll(int sh, int count) {
    scroll = SDL_max(0, SDL_min(scroll, count - visibleRows(sh)));
}

void LayersPanel::scrollBy(int rows, int sh, int count) {
    scroll += rows;
    clampScroll(sh, count);
}

void LayersPanel::beginRename(const std::vector<Tileset>& sets, int index, int sh) {
    const Tileset& t = sets[index];
    renaming = WindowRef{t.kind, t.id};
    editText = t.name;
    while (textWidth(editText.c_str()) > NAME_W) editText.pop_back();
    int row = (int)sets.size() - 1 - index;  // rows list the windows front to back
    if (row < scroll) scroll = row;
    else if (row >= scroll + visibleRows(sh)) scroll = row - visibleRows(sh) + 1;
    clampScroll(sh, (int)sets.size());
    SDL_StartTextInput();  // typed characters arrive as SDL_TEXTINPUT, whatever the layout
}

void LayersPanel::endRename(std::vector<Tileset>& sets, bool keep) {
    int i = findWindow(sets, renaming);
    size_t first = editText.find_first_not_of(' '), last = editText.find_last_not_of(' ');
    if (keep && i >= 0 && first != std::string::npos)  // trimmed; blank keeps the old name
        sets[i].name = editText.substr(first, last - first + 1);
    renaming = WindowRef{};
    editText.clear();
    SDL_StopTextInput();
}

void LayersPanel::onText(const char* s) {
    for (; *s; ++s) {
        char c = *s;
        if (c < 32 || c > 126) continue;  // only what the UI font draws: printable ASCII
        editText += c;
        if (textWidth(editText.c_str()) > NAME_W) editText.pop_back();  // keep it in the row
    }
}

void LayersPanel::onBackspace() {
    if (!editText.empty()) editText.pop_back();
}

// Trash can centered in `b`, in the current draw color.
static void drawTrash(SDL_Renderer* r, const SDL_Rect& b) {
    const int x = b.x + b.w / 2 - 6, y = b.y + b.h / 2 - 7;  // 12 x 14
    const SDL_Rect parts[] = {
        {x + 4, y, 4, 1},       // handle
        {x, y + 2, 12, 2},      // lid
        {x + 1, y + 5, 1, 9},   // sides and bottom
        {x + 10, y + 5, 1, 9},
        {x + 2, y + 13, 8, 1},
        {x + 4, y + 6, 1, 6},   // ribs
        {x + 7, y + 6, 1, 6},
    };
    SDL_RenderFillRects(r, parts, (int)(sizeof parts / sizeof parts[0]));
}

void LayersPanel::draw(SDL_Renderer* r, int sw, int sh, const std::vector<Tileset>& sets,
                       int hover, int selected, int my, bool deleteHover, bool overlayHover) {
    const int count = (int)sets.size();
    clampScroll(sh, count);  // the window or the list may have shrunk
    const int x0 = sw - W;

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_Rect bar{x0, TOP, W, sh - TOP};
    SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
    SDL_RenderFillRect(r, &bar);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
    SDL_RenderDrawLine(r, x0, TOP, x0, sh - 1);

    SDL_SetRenderDrawColor(r, 160, 160, 172, 255);
    drawText(r, "LAYERS", x0 + PAD, TOP + PAD);
    const SDL_Rect del = deleteButton(sw);
    const bool canDelete = selected >= 0 && selected < count;
    if (deleteHover && canDelete) {
        SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
        SDL_RenderFillRect(r, &del);
    }
    const Uint8 fg = canDelete ? 230 : 90;  // dimmed with nothing selected
    SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 255);
    drawTrash(r, del);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);
    SDL_RenderDrawLine(r, x0 + 1, LIST_Y - 1, sw - 1, LIST_Y - 1);

    if (count == 0) {
        SDL_SetRenderDrawColor(r, 110, 110, 122, 255);
        drawText(r, "NONE", x0 + PAD, LIST_Y + PAD);
        return;
    }

    SDL_Rect clip{x0 + 1, LIST_Y, W - 1, sh - LIST_Y};
    SDL_RenderSetClipRect(r, &clip);
    for (int row = scroll; row < count; ++row) {
        int y = LIST_Y + (row - scroll) * ROW_H;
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
        } else if (i == hover || (reordering && i == pressed)) {
            SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
            SDL_RenderFillRect(r, &rc);
        }

        SDL_Color kc = t.paintable() ? FRAME_COLOR_ACTIVE
                     : t.isMap()     ? MAP_FRAME_COLOR_ACTIVE : ANIM_FRAME_COLOR_ACTIVE;
        SDL_Rect chip{x0 + PAD, y + PAD, CHIP, CHIP};
        SDL_SetRenderDrawColor(r, kc.r, kc.g, kc.b, 255);
        SDL_RenderFillRect(r, &chip);

        const int tx = chip.x + CHIP + PAD;
        if (renaming && t.kind == renaming.kind && t.id == renaming.id) {
            SDL_Rect field{tx - 4, y + 3, NAME_W + 12, ROW_H - 6};
            SDL_SetRenderDrawColor(r, 24, 24, 30, 255);
            SDL_RenderFillRect(r, &field);
            SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
            SDL_RenderDrawRect(r, &field);
            drawText(r, editText.c_str(), tx, y + PAD);
            if (SDL_GetTicks() / 500 % 2 == 0) {  // blinking caret after the text
                int cx = tx + (editText.empty() ? 0 : textWidth(editText.c_str()) + 1);
                SDL_Rect caret{cx, y + PAD - 2, 2, TEXT_H + 4};
                SDL_RenderFillRect(r, &caret);
            }
        } else {
            SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
            SDL_Rect nameClip{tx, y, NAME_W + 4, SDL_min(ROW_H, sh - y)};  // long names get cut off
            SDL_RenderSetClipRect(r, &nameClip);
            drawText(r, t.name.c_str(), tx, y + PAD);
            SDL_RenderSetClipRect(r, &clip);
        }
        drawSwatch(r, overlaySwatch(y, sw), t.overlay, false, overlayHover && i == hover);
    }
    if (reordering && pressed >= 0 && pressed < count) {
        // Drop marker: a line in the gap the dragged layer would move to, unless it stays put.
        int row = count - 1 - pressed;
        int gap = gapAt(my, count);
        if (gap != row && gap != row + 1) {
            int y = LIST_Y + (gap - scroll) * ROW_H;
            SDL_Rect line{x0 + 1, y - 1, W - 1, 3};
            SDL_SetRenderDrawColor(r, SELECT_COLOR.r, SELECT_COLOR.g, SELECT_COLOR.b, 255);
            SDL_RenderFillRect(r, &line);
        }
    }
    SDL_RenderSetClipRect(r, nullptr);
}
