#include "toolbox.h"
#include "config.h"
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
    SDL_Rect bar{0, 0, W, sh};
    SDL_SetRenderDrawColor(r, 40, 40, 48, 255);
    SDL_RenderFillRect(r, &bar);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 30);  // edge against the canvas
    SDL_RenderDrawLine(r, W - 1, 0, W - 1, sh - 1);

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

void drawHud(SDL_Renderer* r, int zoom, SDL_Color brush, bool tileTool,
             const Tileset* pickSrc, int pickIndex, const char* status, bool statusError) {
    char label[32];
    if (!tileTool)    std::snprintf(label, sizeof label, "ZOOM %dx", zoom);
    else if (pickSrc) std::snprintf(label, sizeof label, "ZOOM %dx  TILE %d", zoom, pickIndex);
    else              std::snprintf(label, sizeof label, "ZOOM %dx  PICK A TILE", zoom);
    const int pad = 6, margin = 10, textH = 7 * FONT_SCALE;
    int textW = textWidth(label, FONT_SCALE);
    int swatch = textH;
    SDL_Rect bg{Toolbox::W + margin, margin, textW + 3 * pad + swatch, textH + 2 * pad};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    drawText(r, label, bg.x + pad, margin + pad, FONT_SCALE);

    SDL_Rect sw{bg.x + 2 * pad + textW, margin + pad, swatch, swatch};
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
        SDL_Rect box{bg.x, bg.y + bg.h + pad, textWidth(status, FONT_SCALE) + 2 * pad, bg.h};
        SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
        SDL_RenderFillRect(r, &box);
        if (statusError) SDL_SetRenderDrawColor(r, 255, 110, 110, 255);
        else             SDL_SetRenderDrawColor(r, 130, 220, 140, 255);
        drawText(r, status, box.x + pad, box.y + pad, FONT_SCALE);
    }
}
