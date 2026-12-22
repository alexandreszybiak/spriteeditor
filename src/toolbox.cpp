#include "toolbox.h"
#include "config.h"
#include "layers_panel.h"
#include "text.h"
#include "tileset.h"
#include <cstdio>

int Toolbox::buttonAt(int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = 0; i < COUNT; ++i) {
        SDL_Rect b = button(i);
        if (SDL_PointInRect(&p, &b)) return i;
    }
    return -1;
}

constexpr int PALETTE_SIZE = (int)(sizeof PALETTE / sizeof PALETTE[0]);

int Toolbox::swatchAt(int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = 0; i < PALETTE_SIZE; ++i) {
        SDL_Rect s = swatch(i);
        if (SDL_PointInRect(&p, &s)) return i;
    }
    return -1;
}

static bool sameColor(SDL_Color a, SDL_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

void Toolbox::draw(SDL_Renderer* r, int sh, Tool current, int hover, int hoverSwatch,
                   SDL_Color brush) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_Rect bar{0, MENU_BAR_H, W, sh - MENU_BAR_H};
    SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
    SDL_RenderFillRect(r, &bar);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
    SDL_RenderDrawLine(r, W - 1, MENU_BAR_H, W - 1, sh - 1);

    for (int i = 0; i < COUNT; ++i) {
        SDL_Rect b = button(i);
        if (TOOLS[i] == current)  SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
        else if (i == hover)      SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
        else                      continue;
        SDL_RenderFillRect(r, &b);
    }
    for (int i = 0; i < COUNT; ++i) {
        SDL_Rect b = button(i);
        int ox = b.x + (BTN - ICON * ICON_SCALE) / 2, oy = b.y + (BTN - ICON * ICON_SCALE) / 2;
        for (int y = 0; y < ICON; ++y)
            for (int x = 0; x < ICON; ++x) {
                SDL_Color c;
                switch (ICONS[i][y][x]) {
                case '#': c = {235, 235, 240, 255}; break;
                case 's': c = { 60,  60,  72, 255}; break;
                case 'h': c = {176, 124,  76, 255}; break;
                case 'c': c = {brush.r, brush.g, brush.b, 255}; break;
                case 'w': c = {120, 140, 200, 255}; break;
                case 'p': c = {236, 130, 150, 255}; break;
                case 't': c = TILE_PICK_COLOR; break;
                case 'g': c = { 96,  96, 112, 255}; break;
                default: continue;
                }
                SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
                SDL_Rect px{ox + x * ICON_SCALE, oy + y * ICON_SCALE, ICON_SCALE, ICON_SCALE};
                SDL_RenderFillRect(r, &px);
            }
    }

    for (int i = 0; i < PALETTE_SIZE; ++i) {
        SDL_Rect s = swatch(i);
        SDL_Color c = PALETTE[i];
        SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 255);
        SDL_RenderFillRect(r, &s);
        if (sameColor(c, brush)) {  // the current brush color: 2px white ring in the gap around it
            SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
            SDL_Rect ring{s.x - 2, s.y - 2, s.w + 4, s.h + 4};
            SDL_RenderDrawRect(r, &ring);
            SDL_Rect inner{s.x - 1, s.y - 1, s.w + 2, s.h + 2};
            SDL_RenderDrawRect(r, &inner);
        } else {
            // A thin edge so dark colors stay visible on the bar; brighter when hovered.
            SDL_SetRenderDrawColor(r, 255, 255, 255, i == hoverSwatch ? 160 : 50);
            SDL_RenderDrawRect(r, &s);
        }
    }
}

SDL_Rect PropertyBar::bar(int sw) {
    return SDL_Rect{Toolbox::W, Y, SDL_max(0, sw - Toolbox::W - LayersPanel::W), H};
}

static int toolIndex(Tool t) {
    for (int i = 0; i < Toolbox::COUNT; ++i)
        if (Toolbox::TOOLS[i] == t) return i;
    return 0;
}

static constexpr const char* CONTIGUOUS = "Contiguous";
static constexpr const char* SNAP = "Snap";

// Left edge of the tool's options: after its name and a separator.
static int optionsX(Tool current) {
    return Toolbox::W + PropertyBar::PAD + textWidth(Toolbox::NAMES[toolIndex(current)]) +
           2 * PropertyBar::PAD + 1;
}

// Clickable area of a control (checkbox or radio button) at x with its label.
static SDL_Rect controlRect(int x, const char* label) {
    using P = PropertyBar;
    return SDL_Rect{x - 4, P::Y + (P::H - P::BOX) / 2 - 4, P::BOX + 6 + textWidth(label) + 8, P::BOX + 8};
}

SDL_Rect PropertyBar::itemRect(Tool current, int item) {
    if (current == Tool::Move && item == ITEM_SNAP) return controlRect(optionsX(current), SNAP);
    if (!hasFillOptions(current) || item < 0 || item >= ITEM_SCOPE + SCOPE_COUNT)
        return SDL_Rect{0, 0, 0, 0};
    SDL_Rect a = controlRect(optionsX(current), CONTIGUOUS);
    if (item == ITEM_CONTIGUOUS) return a;
    int x = a.x + a.w + 2 * PAD + 1 + 4;  // after a separator
    for (int i = 0; i < item - ITEM_SCOPE; ++i) {
        SDL_Rect s = controlRect(x, SCOPE_NAMES[i]);
        x = s.x + s.w + 8 + 4;
    }
    return controlRect(x, SCOPE_NAMES[item - ITEM_SCOPE]);
}

int PropertyBar::itemAt(Tool current, int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = 0; i < ITEM_COUNT; ++i) {
        SDL_Rect a = itemRect(current, i);
        if (SDL_PointInRect(&p, &a)) return i;
    }
    return -1;
}

// Filled disc of diameter d with top-left corner (x, y).
static void fillDisc(SDL_Renderer* r, int x, int y, int d) {
    const float c = (d - 1) / 2.0f, rad2 = d * d / 4.0f;
    for (int j = 0; j < d; ++j) {
        int x0 = -1, x1 = -1;
        for (int i = 0; i < d; ++i) {
            float dx = i - c, dy = j - c;
            if (dx * dx + dy * dy <= rad2) { if (x0 < 0) x0 = i; x1 = i; }
        }
        if (x0 >= 0) SDL_RenderDrawLine(r, x + x0, y + j, x + x1, y + j);
    }
}

// Checkbox item `item` of the bar, with its label; dimmed and without hover when not `enabled`.
static void drawCheckbox(SDL_Renderer* r, Tool current, int item, const char* label, bool checked,
                         bool enabled, int hover) {
    using P = PropertyBar;
    const Uint8 fg = enabled ? 230 : 110;
    SDL_Rect area = P::itemRect(current, item);
    if (hover == item && enabled) {
        SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
        SDL_RenderFillRect(r, &area);
    }
    SDL_Rect box{area.x + 4, P::Y + (P::H - P::BOX) / 2, P::BOX, P::BOX};
    if (checked) {
        if (enabled) SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
        else         SDL_SetRenderDrawColor(r, 70, 76, 96, 255);
        SDL_RenderFillRect(r, &box);
        SDL_SetRenderDrawColor(r, fg + 25, fg + 25, fg + 25, 255);  // check mark
        const int x0 = box.x + 2, y0 = box.y + box.h / 2;
        for (int k = 0; k < 2; ++k) {
            SDL_RenderDrawLine(r, x0, y0 + k - 1, x0 + 3, y0 + 3 + k - 1);
            SDL_RenderDrawLine(r, x0 + 3, y0 + 3 + k - 1, box.x + box.w - 3, box.y + 2 + k);
        }
    }
    SDL_SetRenderDrawColor(r, fg, fg, fg + 5, 255);
    SDL_RenderDrawRect(r, &box);
    drawText(r, label, box.x + P::BOX + 6, P::Y + (P::H - TEXT_H) / 2);
}

void PropertyBar::draw(SDL_Renderer* r, int sw, Tool current, bool contiguous, FillScope scope,
                       bool snap, int hover) {
    SDL_Rect b = bar(sw);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
    SDL_RenderFillRect(r, &b);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
    SDL_RenderDrawLine(r, b.x, b.y + b.h - 1, b.x + b.w - 1, b.y + b.h - 1);

    const int textY = Y + (H - TEXT_H) / 2;
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    drawText(r, Toolbox::NAMES[toolIndex(current)], b.x + PAD, textY);
    const int sepX = optionsX(current) - PAD - 1;
    SDL_SetRenderDrawColor(r, 255, 255, 255, 40);
    SDL_RenderDrawLine(r, sepX, Y + 6, sepX, Y + H - 7);

    if (current == Tool::Move)
        drawCheckbox(r, current, ITEM_SNAP, SNAP, snap, true, hover);

    if (hasFillOptions(current)) {
        // Contiguous means nothing when every tileset is acted on: shown dimmed, unclickable.
        drawCheckbox(r, current, ITEM_CONTIGUOUS, CONTIGUOUS, contiguous,
                     scope != FillScope::All, hover);
        SDL_Rect area = itemRect(current, ITEM_CONTIGUOUS);
        const int sep2X = area.x + area.w + PAD;
        SDL_SetRenderDrawColor(r, 255, 255, 255, 40);
        SDL_RenderDrawLine(r, sep2X, Y + 6, sep2X, Y + H - 7);

        for (int i = 0; i < SCOPE_COUNT; ++i) {  // radio buttons
            SDL_Rect a = itemRect(current, ITEM_SCOPE + i);
            if (hover == ITEM_SCOPE + i) {
                SDL_SetRenderDrawColor(r, 66, 66, 78, 255);
                SDL_RenderFillRect(r, &a);
            }
            const int bx = a.x + 4, by = Y + (H - BOX) / 2;
            SDL_SetRenderDrawColor(r, 230, 230, 235, 255);  // ring
            fillDisc(r, bx, by, BOX);
            SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
            fillDisc(r, bx + 1, by + 1, BOX - 2);
            if ((int)scope == i) {
                SDL_SetRenderDrawColor(r, 70, 110, 200, 255);
                fillDisc(r, bx + 3, by + 3, BOX - 6);
            }
            SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
            drawText(r, SCOPE_NAMES[i], bx + BOX + 6, textY);
        }
    }
}

void drawHud(SDL_Renderer* r, int zoom, SDL_Color brush, bool tileTool,
             const Tileset* pickSrc, int pickIndex, const char* status, bool statusError) {
    char label[32];
    if (!tileTool)    std::snprintf(label, sizeof label, "ZOOM %dx", zoom);
    else if (pickSrc) std::snprintf(label, sizeof label, "ZOOM %dx  TILE %d", zoom, pickIndex);
    else              std::snprintf(label, sizeof label, "ZOOM %dx  PICK A TILE", zoom);
    const int pad = 6, margin = 10, textH = TEXT_H, top = PropertyBar::Y + PropertyBar::H + margin;
    int textW = textWidth(label);
    int swatch = textH;
    SDL_Rect bg{Toolbox::W + margin, top, textW + 3 * pad + swatch, textH + 2 * pad};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    drawText(r, label, bg.x + pad, top + pad);

    SDL_Rect sw{bg.x + 2 * pad + textW, top + pad, swatch, swatch};
    if (!tileTool) {
        SDL_SetRenderDrawColor(r, brush.r, brush.g, brush.b, 255);
        SDL_RenderFillRect(r, &sw);
    } else if (pickSrc) {
        SDL_Rect src = pickSrc->tileRect(pickIndex);
        SDL_SetRenderDrawColor(r, 64, 64, 72, 255);  // behind transparent pixels
        SDL_RenderFillRect(r, &sw);
        SDL_RenderCopy(r, pickSrc->tex, &src, &sw);
    }
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    SDL_RenderDrawRect(r, &sw);

    if (status) {
        SDL_Rect box{bg.x, bg.y + bg.h + pad, textWidth(status) + 2 * pad, bg.h};
        SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
        SDL_RenderFillRect(r, &box);
        if (statusError) SDL_SetRenderDrawColor(r, 255, 110, 110, 255);
        else             SDL_SetRenderDrawColor(r, 130, 220, 140, 255);
        drawText(r, status, box.x + pad, box.y + pad);
    }
}
