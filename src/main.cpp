// Basic sprite editor: brush, eraser, 8-color palette.
// Controls: left mouse = use tool, B = brush, E = eraser, 1-8 = pick color,
//           Ctrl+S = save sprite.bmp, Ctrl+N = clear canvas,
//           F11 = toggle fullscreen, Esc = quit.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// ---- Layout -----------------------------------------------------------------
constexpr int GRID      = 32;                 // sprite is GRID x GRID pixels
constexpr int CELL      = 16;                 // on-screen size of one sprite pixel
constexpr int MARGIN    = 16;
constexpr int CANVAS_PX = GRID * CELL;        // 512
constexpr int BTN       = 48;
constexpr int GAP       = 16;
constexpr int PANEL_X   = MARGIN * 2 + CANVAS_PX;
constexpr int PANEL_W   = BTN * 2 + GAP;
constexpr int PALETTE_Y = MARGIN + BTN + 32;
constexpr int PREVIEW_Y = PALETTE_Y + 4 * (BTN + GAP) + 16;
constexpr int WIN_W     = PANEL_X + PANEL_W + MARGIN;
constexpr int WIN_H     = CANVAS_PX + MARGIN * 2;

// ARGB8888 colors; 0 = transparent.
const Uint32 PALETTE[8] = {
    0xFF000000, 0xFFFFFFFF, 0xFFE03C3C, 0xFFF09A30,
    0xFFF0E040, 0xFF40C050, 0xFF3C78E0, 0xFF9C50D0,
};

enum Tool { BRUSH, ERASER };

struct Editor {
    Uint32 pixels[GRID * GRID] = {};
    Tool   tool     = BRUSH;
    int    color    = 0;
    bool   painting = false;
    int    lastX = 0, lastY = 0;
    bool   dirty = true;
};

// ---- Helpers ----------------------------------------------------------------
static const SDL_Rect CANVAS_RECT = {MARGIN, MARGIN, CANVAS_PX, CANVAS_PX};

static SDL_Rect toolRect(int i)   { return {PANEL_X + i * (BTN + GAP), MARGIN, BTN, BTN}; }
static SDL_Rect swatchRect(int i) { return {PANEL_X + (i % 2) * (BTN + GAP), PALETTE_Y + (i / 2) * (BTN + GAP), BTN, BTN}; }

static bool inside(const SDL_Rect& r, int x, int y) {
    SDL_Point p = {x, y};
    return SDL_PointInRect(&p, &r);
}

static void setColor(SDL_Renderer* r, Uint32 argb) {
    SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
}

static void drawBorder(SDL_Renderer* r, SDL_Rect rc, int pad, int thickness, Uint32 argb) {
    setColor(r, argb);
    for (int t = 0; t < thickness; ++t) {
        SDL_Rect o = {rc.x - pad - t, rc.y - pad - t, rc.w + 2 * (pad + t), rc.h + 2 * (pad + t)};
        SDL_RenderDrawRect(r, &o);
    }
}

static void fill(SDL_Renderer* r, SDL_Rect rc, Uint32 argb) {
    setColor(r, argb);
    SDL_RenderFillRect(r, &rc);
}

// ---- Painting ---------------------------------------------------------------
static void plot(Editor& ed, int x, int y) {
    if (x < 0 || y < 0 || x >= GRID || y >= GRID) return;
    ed.pixels[y * GRID + x] = (ed.tool == BRUSH) ? PALETTE[ed.color] : 0;
    ed.dirty = true;
}

// Bresenham line so fast mouse drags don't leave gaps.
static void line(Editor& ed, int x0, int y0, int x1, int y1) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        plot(ed, x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void mouseToCell(int mx, int my, int& cx, int& cy) {
    cx = SDL_clamp((mx - MARGIN) / CELL, 0, GRID - 1);
    cy = SDL_clamp((my - MARGIN) / CELL, 0, GRID - 1);
}

static bool saveBMP(Editor& ed, const char* path) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(
        ed.pixels, GRID, GRID, 32, GRID * 4, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return false;
    bool ok = SDL_SaveBMP(s, path) == 0;
    SDL_FreeSurface(s);
    return ok;
}

// ---- Icons ------------------------------------------------------------------
static void drawBrushIcon(SDL_Renderer* r, SDL_Rect b, Uint32 tipColor) {
    setColor(r, 0xFF8B5A2B); // wooden handle
    for (int o = -2; o <= 2; ++o)
        SDL_RenderDrawLine(r, b.x + 36 + o, b.y + 8, b.x + 24 + o, b.y + 28);
    fill(r, {b.x + 18, b.y + 26, 10, 6}, 0xFFB0B0B0);          // ferrule
    fill(r, {b.x + 12, b.y + 31, 12, 10}, tipColor);           // bristles
    drawBorder(r, {b.x + 12, b.y + 31, 12, 10}, 0, 1, 0xFF202020);
}

static void drawEraserIcon(SDL_Renderer* r, SDL_Rect b) {
    fill(r, {b.x + 8,  b.y + 16, 14, 18}, 0xFFF08CA8);         // pink rubber
    fill(r, {b.x + 22, b.y + 16, 18, 18}, 0xFF7FB2E5);         // sleeve
    drawBorder(r, {b.x + 8, b.y + 16, 32, 18}, 0, 1, 0xFF202020);
}

// ---- Main -------------------------------------------------------------------
int main(int, char**) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0"); // nearest-neighbor: crisp pixels
    SDL_Window* window = SDL_CreateWindow("Sprite Editor",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WIN_W, WIN_H,
        SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!renderer) {
        std::fprintf(stderr, "SDL setup failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    // Draw in fixed layout coordinates; SDL scales them to fit the screen
    // (letterboxed) and converts mouse event coordinates back automatically.
    SDL_RenderSetLogicalSize(renderer, WIN_W, WIN_H);

    // Sprite texture (updated when the canvas changes).
    SDL_Texture* spriteTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING, GRID, GRID);
    SDL_SetTextureBlendMode(spriteTex, SDL_BLENDMODE_BLEND);

    // Checkerboard shown behind transparent pixels (2x2 checks per sprite pixel).
    SDL_Texture* checkerTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STATIC, GRID * 2, GRID * 2);
    {
        static Uint32 checker[GRID * 2 * GRID * 2];
        for (int y = 0; y < GRID * 2; ++y)
            for (int x = 0; x < GRID * 2; ++x)
                checker[y * GRID * 2 + x] = ((x + y) & 1) ? 0xFF9A9A9A : 0xFFC8C8C8;
        SDL_UpdateTexture(checkerTex, nullptr, checker, GRID * 2 * 4);
    }

    Editor ed;
    bool running = true;
    // The title bar is hidden in fullscreen, so saving also flashes the canvas border.
    Uint64 saveFlashUntil = 0;
    Uint32 saveFlashColor = 0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                running = false;
                break;

            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button != SDL_BUTTON_LEFT) break;
                if (inside(CANVAS_RECT, e.button.x, e.button.y)) {
                    ed.painting = true;
                    mouseToCell(e.button.x, e.button.y, ed.lastX, ed.lastY);
                    plot(ed, ed.lastX, ed.lastY);
                } else {
                    for (int i = 0; i < 2; ++i)
                        if (inside(toolRect(i), e.button.x, e.button.y)) ed.tool = (Tool)i;
                    for (int i = 0; i < 8; ++i)
                        if (inside(swatchRect(i), e.button.x, e.button.y)) { ed.color = i; ed.tool = BRUSH; }
                }
                break;

            case SDL_MOUSEMOTION:
                if (ed.painting && (e.motion.state & SDL_BUTTON_LMASK)) {
                    int cx, cy;
                    mouseToCell(e.motion.x, e.motion.y, cx, cy);
                    line(ed, ed.lastX, ed.lastY, cx, cy);
                    ed.lastX = cx; ed.lastY = cy;
                }
                break;

            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT) ed.painting = false;
                break;

            case SDL_KEYDOWN: {
                SDL_Keycode k = e.key.keysym.sym;
                bool ctrl = (e.key.keysym.mod & KMOD_CTRL) != 0;
                if (k == SDLK_ESCAPE) {
                    running = false;
                } else if (k == SDLK_F11) {
                    bool fs = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                } else if (ctrl && k == SDLK_s) {
                    bool ok = saveBMP(ed, "sprite.bmp");
                    SDL_SetWindowTitle(window, ok ? "Sprite Editor - saved sprite.bmp"
                                                  : "Sprite Editor - save FAILED");
                    saveFlashColor = ok ? 0xFF40E060 : 0xFFE04040;
                    saveFlashUntil = SDL_GetTicks64() + 800;
                } else if (ctrl && k == SDLK_n) {
                    std::memset(ed.pixels, 0, sizeof ed.pixels);
                    ed.dirty = true;
                } else if (k == SDLK_b) {
                    ed.tool = BRUSH;
                } else if (k == SDLK_e) {
                    ed.tool = ERASER;
                } else if (k >= SDLK_1 && k <= SDLK_8) {
                    ed.color = k - SDLK_1;
                    ed.tool = BRUSH;
                }
                break;
            }
            }
        }

        if (ed.dirty) {
            SDL_UpdateTexture(spriteTex, nullptr, ed.pixels, GRID * 4);
            ed.dirty = false;
        }

        // Background
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer, 40, 40, 48, 255);
        SDL_RenderClear(renderer);

        // Canvas: checkerboard, sprite, grid
        SDL_RenderCopy(renderer, checkerTex, nullptr, &CANVAS_RECT);
        SDL_RenderCopy(renderer, spriteTex, nullptr, &CANVAS_RECT);

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 40);
        for (int i = 1; i < GRID; ++i) {
            int p = MARGIN + i * CELL;
            SDL_RenderDrawLine(renderer, p, MARGIN, p, MARGIN + CANVAS_PX - 1);
            SDL_RenderDrawLine(renderer, MARGIN, p, MARGIN + CANVAS_PX - 1, p);
        }
        drawBorder(renderer, CANVAS_RECT, 1, 1, 0xFF15151A);
        if (SDL_GetTicks64() < saveFlashUntil)
            drawBorder(renderer, CANVAS_RECT, 2, 4, saveFlashColor);

        // Hover highlight (mouse state is in window pixels; convert to layout coords)
        int wx, wy;
        SDL_GetMouseState(&wx, &wy);
        float lx, ly;
        SDL_RenderWindowToLogical(renderer, wx, wy, &lx, &ly);
        int mx = (int)lx, my = (int)ly;
        if (inside(CANVAS_RECT, mx, my)) {
            int cx, cy;
            mouseToCell(mx, my, cx, cy);
            SDL_Rect hc = {MARGIN + cx * CELL, MARGIN + cy * CELL, CELL, CELL};
            drawBorder(renderer, hc, 0, 1, 0xC0FFFFFF);
        }

        // Tool buttons
        for (int i = 0; i < 2; ++i) {
            SDL_Rect b = toolRect(i);
            bool hover = inside(b, mx, my);
            fill(renderer, b, hover ? 0xFF5A5A68 : 0xFF4A4A56);
            if (i == BRUSH) drawBrushIcon(renderer, b, PALETTE[ed.color]);
            else            drawEraserIcon(renderer, b);
            if (ed.tool == i) drawBorder(renderer, b, 2, 3, 0xFFFFFFFF);
        }

        // Palette swatches
        for (int i = 0; i < 8; ++i) {
            SDL_Rect s = swatchRect(i);
            fill(renderer, s, PALETTE[i]);
            drawBorder(renderer, s, 0, 1, 0xFF15151A);
            if (ed.color == i) drawBorder(renderer, s, 2, 3, 0xFFFFFFFF);
            else if (inside(s, mx, my)) drawBorder(renderer, s, 1, 1, 0xFFAAAAAA);
        }

        // Current color preview
        SDL_Rect preview = {PANEL_X, PREVIEW_Y, PANEL_W, BTN};
        fill(renderer, preview, PALETTE[ed.color]);
        drawBorder(renderer, preview, 0, 1, 0xFF15151A);

        // Sprite at 1:1 and 2:1 below the preview
        SDL_Rect actual = {PANEL_X, PREVIEW_Y + BTN + GAP, GRID, GRID};
        SDL_Rect dbl    = {PANEL_X + GRID + GAP, PREVIEW_Y + BTN + GAP, GRID * 2, GRID * 2};
        SDL_RenderCopy(renderer, checkerTex, nullptr, &actual);
        SDL_RenderCopy(renderer, spriteTex, nullptr, &actual);
        SDL_RenderCopy(renderer, checkerTex, nullptr, &dbl);
        SDL_RenderCopy(renderer, spriteTex, nullptr, &dbl);

        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(checkerTex);
    SDL_DestroyTexture(spriteTex);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
