// SpriteEditor: infinite grid canvas with pan, zoom and pixel tilesets you can paint in.
// Controls:
//   Pan:     middle-drag, right-drag, or hold Space + left-drag; arrow keys
//   Zoom:    integer levels 1x-8x; mouse wheel (around the cursor); +/- keys (around screen center)
//   Menu:    right-click (without dragging) > Add Tileset
//   Brush:   left-drag inside a tileset        1-8: pick brush color
//   Home:    reset view        F11: toggle fullscreen        Esc: close menu / quit
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

constexpr int   MIN_ZOOM       = 1;
constexpr int   MAX_ZOOM       = 8;
constexpr float GRID_STEP      = 16.0f;  // minor grid spacing in world units (fixed at every zoom)
constexpr int   MAJOR_EVERY    = 8;      // a major line every N minor lines
constexpr float KEY_PAN_SPEED  = 800.0f; // screen px per second
constexpr int   TILESET_W      = 128;    // new tileset size in pixels (8x8 tiles of 16px)
constexpr int   TILESET_H      = 128;
constexpr int   CHECKER        = 4;      // transparency checkerboard cell size in tileset pixels
constexpr int   DRAG_THRESHOLD = 4;      // right-button movement (px) before a click becomes a pan
constexpr int   FONT_SCALE     = 2;      // HUD/menu text: each font pixel is this many screen px
// Tileset window frame, in screen pixels (stays the same size at every zoom).
constexpr int   FRAME_BORDER   = 4;      // left, right and bottom edges
constexpr int   TITLE_H        = 24;     // top bar: drag it to move the tileset
constexpr SDL_Color FRAME_COLOR        = { 58,  96, 168, 255};
constexpr SDL_Color FRAME_COLOR_ACTIVE = { 84, 130, 214, 255};  // hovered or being dragged

static const SDL_Color PALETTE[8] = {
    {  0,   0,   0, 255}, {255, 255, 255, 255}, {220,  60,  60, 255}, {240, 150,  50, 255},
    {240, 220,  70, 255}, { 80, 190,  90, 255}, { 70, 120, 220, 255}, {150,  80, 200, 255},
};

// Camera: (x, y) is the world point shown at the screen's top-left corner.
struct Camera {
    float x = 0, y = 0;
    int zoom = 1;  // integer magnification: 1 world pixel = `zoom` screen pixels

    float toScreenX(float wx) const { return (wx - x) * zoom; }
    float toScreenY(float wy) const { return (wy - y) * zoom; }
    float toWorldX(float sx)  const { return sx / zoom + x; }
    float toWorldY(float sy)  const { return sy / zoom + y; }

    // Step the zoom level by `steps`, keeping the world point under screen (sx, sy) fixed.
    void zoomAt(float sx, float sy, int steps) {
        float wx = toWorldX(sx), wy = toWorldY(sy);
        zoom = SDL_clamp(zoom + steps, MIN_ZOOM, MAX_ZOOM);
        x = wx - sx / zoom;
        y = wy - sy / zoom;
    }

    // Put world origin at the screen center at zoom 1.
    void reset(int w, int h) {
        zoom = 1;
        x = -w / 2.0f;
        y = -h / 2.0f;
    }
};

// A pixel canvas placed in the world. (x, y) is its top-left corner in world pixels.
struct Tileset {
    int id = 0;  // shown in the title bar
    int x = 0, y = 0, w = 0, h = 0;
    std::vector<SDL_Color> pixels;  // RGBA bytes in memory order, matches SDL_PIXELFORMAT_RGBA32
    SDL_Texture* tex = nullptr;
    bool dirty = true;

    bool contains(int wx, int wy) const { return wx >= x && wx < x + w && wy >= y && wy < y + h; }

    void set(int wx, int wy, SDL_Color c) {
        if (!contains(wx, wy)) return;
        pixels[(wy - y) * w + (wx - x)] = c;
        dirty = true;
    }

    // Bresenham line in world pixels, so fast strokes have no gaps.
    void line(int x0, int y0, int x1, int y1, SDL_Color c) {
        int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        for (;;) {
            set(x0, y0, c);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }
};

static bool createTileset(SDL_Renderer* r, std::vector<Tileset>& sets, int id, int wx, int wy) {
    Tileset t;
    t.id = id;
    t.x = wx; t.y = wy; t.w = TILESET_W; t.h = TILESET_H;
    t.pixels.assign((size_t)t.w * t.h, SDL_Color{0, 0, 0, 0});
    t.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, t.w, t.h);
    if (!t.tex) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetTextureBlendMode(t.tex, SDL_BLENDMODE_BLEND);
    sets.push_back(std::move(t));
    return true;
}

// Screen rect covering world rect (wx, wy, ww, wh); edges rounded so adjacent rects meet exactly.
static SDL_Rect worldRect(const Camera& cam, int wx, int wy, int ww, int wh) {
    int x0 = (int)std::lround(cam.toScreenX((float)wx));
    int y0 = (int)std::lround(cam.toScreenY((float)wy));
    int x1 = (int)std::lround(cam.toScreenX((float)(wx + ww)));
    int y1 = (int)std::lround(cam.toScreenY((float)(wy + wh)));
    return SDL_Rect{x0, y0, x1 - x0, y1 - y0};
}

// Screen-space parts of a tileset window.
struct TilesetLayout {
    SDL_Rect body;   // the pixel canvas
    SDL_Rect frame;  // whole window, including title bar and borders
    SDL_Rect title;  // drag handle
};

static TilesetLayout layoutOf(const Camera& cam, const Tileset& t) {
    TilesetLayout l;
    l.body  = worldRect(cam, t.x, t.y, t.w, t.h);
    l.frame = {l.body.x - FRAME_BORDER, l.body.y - TITLE_H,
               l.body.w + 2 * FRAME_BORDER, l.body.h + TITLE_H + FRAME_BORDER};
    l.title = {l.frame.x, l.frame.y, l.frame.w, TITLE_H};
    return l;
}

enum class Part { None, Title, Body, Border };
struct Hit { int index = -1; Part part = Part::None; };

// Topmost tileset window under screen point (sx, sy), and which part of it was hit.
static Hit hitTest(const std::vector<Tileset>& sets, const Camera& cam, int sx, int sy) {
    SDL_Point p{sx, sy};
    for (int i = (int)sets.size() - 1; i >= 0; --i) {
        TilesetLayout l = layoutOf(cam, sets[i]);
        if (!SDL_PointInRect(&p, &l.frame)) continue;
        if (SDL_PointInRect(&p, &l.title)) return {i, Part::Title};
        if (SDL_PointInRect(&p, &l.body))  return {i, Part::Body};
        return {i, Part::Border};
    }
    return {};
}

static void drawText(SDL_Renderer* r, const char* text, int x, int y, int scale);

static void drawTileset(SDL_Renderer* r, const Camera& cam, Tileset& t, int sw, int sh, bool active) {
    TilesetLayout l = layoutOf(cam, t);
    const SDL_Rect& dst = l.body;
    SDL_Rect screen{0, 0, sw, sh};
    if (!SDL_HasIntersection(&l.frame, &screen)) return;

    // Window frame: drop shadow, colored border with a thick title bar, title text.
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 80);
    SDL_Rect shadow{l.frame.x + 4, l.frame.y + 4, l.frame.w, l.frame.h};
    SDL_RenderFillRect(r, &shadow);
    SDL_Color fc = active ? FRAME_COLOR_ACTIVE : FRAME_COLOR;
    SDL_SetRenderDrawColor(r, fc.r, fc.g, fc.b, 255);
    SDL_RenderFillRect(r, &l.frame);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 40);  // subtle highlight along the top edge
    SDL_RenderDrawLine(r, l.frame.x, l.frame.y, l.frame.x + l.frame.w - 1, l.frame.y);

    char title[32];
    std::snprintf(title, sizeof title, "Tileset %d", t.id);
    SDL_Rect clip{l.title.x + 6, l.title.y, SDL_max(0, l.title.w - 12), l.title.h};
    SDL_RenderSetClipRect(r, &clip);  // long titles get cut off at small zoom
    SDL_SetRenderDrawColor(r, 240, 240, 245, 255);
    drawText(r, title, l.title.x + 8, l.title.y + (TITLE_H - 7 * FONT_SCALE) / 2, FONT_SCALE);
    SDL_RenderSetClipRect(r, nullptr);

    if (t.dirty) {
        SDL_UpdateTexture(t.tex, nullptr, t.pixels.data(), t.w * (int)sizeof(SDL_Color));
        t.dirty = false;
    }

    // Checkerboard behind the pixels so transparent areas are visible.
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    static std::vector<SDL_Rect> dark;
    dark.clear();
    for (int cy = 0; cy < t.h; cy += CHECKER)
        for (int cx = 0; cx < t.w; cx += CHECKER)
            if (((cx + cy) / CHECKER) % 2)
                dark.push_back(worldRect(cam, t.x + cx, t.y + cy, CHECKER, CHECKER));
    SDL_SetRenderDrawColor(r, 70, 70, 78, 255);
    SDL_RenderFillRect(r, &dst);
    SDL_SetRenderDrawColor(r, 58, 58, 66, 255);
    SDL_RenderFillRects(r, dark.data(), (int)dark.size());

    SDL_RenderCopy(r, t.tex, nullptr, &dst);

    // Tile boundaries inside the canvas, matching the background grid's minor lines.
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 28);
    const int step = (int)GRID_STEP;
    for (int gx = step; gx < t.w; gx += step) {
        int sx = (int)std::lround(cam.toScreenX((float)(t.x + gx)));
        SDL_RenderDrawLine(r, sx, dst.y, sx, dst.y + dst.h - 1);
    }
    for (int gy = step; gy < t.h; gy += step) {
        int sy = (int)std::lround(cam.toScreenY((float)(t.y + gy)));
        SDL_RenderDrawLine(r, dst.x, sy, dst.x + dst.w - 1, sy);
    }
}

static void lineColor(SDL_Renderer* r, long long index, bool vertical) {
    if (index == 0) {                       // world axes
        if (vertical) SDL_SetRenderDrawColor(r, 90, 200, 110, 150);  // y axis
        else          SDL_SetRenderDrawColor(r, 220, 90, 90, 150);   // x axis
    } else if (index % MAJOR_EVERY == 0) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 40);
    } else {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 14);
    }
}

static void drawGrid(SDL_Renderer* r, const Camera& cam, int w, int h) {
    // Fixed world spacing: lines stay put and simply spread apart as you zoom in.
    const float step = GRID_STEP;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    long long first = (long long)std::floor(cam.x / step);
    long long last  = (long long)std::ceil(cam.toWorldX((float)w) / step);
    for (long long i = first; i <= last; ++i) {
        float sx = std::round(cam.toScreenX(i * step));
        lineColor(r, i, true);
        SDL_RenderDrawLineF(r, sx, 0, sx, (float)h);
    }

    first = (long long)std::floor(cam.y / step);
    last  = (long long)std::ceil(cam.toWorldY((float)h) / step);
    for (long long i = first; i <= last; ++i) {
        float sy = std::round(cam.toScreenY(i * step));
        lineColor(r, i, false);
        SDL_RenderDrawLineF(r, 0, sy, (float)w, sy);
    }
}

// Tiny 5x7 bitmap font: digits, A-Z and 'x'. Each row's low 5 bits, MSB = left.
// Lowercase letters without their own glyph are drawn as uppercase.
struct Glyph { char c; Uint8 rows[7]; };
static const Glyph FONT[] = {
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}}, {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}}, {'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}}, {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}}, {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}}, {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}}, {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}}, {'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}}, {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}}, {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}}, {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}}, {'N', {0x11,0x11,0x19,0x15,0x13,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}}, {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}}, {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y', {0x11,0x11,0x11,0x0A,0x04,0x04,0x04}}, {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {'x', {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}},
};

static const Glyph* findGlyph(char c) {
    for (const Glyph& g : FONT) if (g.c == c) return &g;
    if (c >= 'a' && c <= 'z') return findGlyph((char)(c - 'a' + 'A'));
    return nullptr;  // space and anything unknown: blank
}

static int textWidth(const char* text, int scale) { return (int)SDL_strlen(text) * 6 * scale - scale; }

// Draw `text` with its top-left at (x, y) in the current draw color; each font pixel is `scale` px.
static void drawText(SDL_Renderer* r, const char* text, int x, int y, int scale) {
    for (; *text; ++text, x += 6 * scale) {
        const Glyph* g = findGlyph(*text);
        if (!g) continue;
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (g->rows[row] & (0x10 >> col)) {
                    SDL_Rect px{x + col * scale, y + row * scale, scale, scale};
                    SDL_RenderFillRect(r, &px);
                }
    }
}

// Top-left HUD: zoom level and the current brush color.
static void drawHud(SDL_Renderer* r, int zoom, SDL_Color brush) {
    char label[16];
    std::snprintf(label, sizeof label, "ZOOM %dx", zoom);
    const int pad = 6, margin = 10, textH = 7 * FONT_SCALE;
    int textW = textWidth(label, FONT_SCALE);
    int swatch = textH;
    SDL_Rect bg{margin, margin, textW + 3 * pad + swatch, textH + 2 * pad};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    drawText(r, label, margin + pad, margin + pad, FONT_SCALE);

    SDL_Rect sw{margin + 2 * pad + textW, margin + pad, swatch, swatch};
    SDL_SetRenderDrawColor(r, brush.r, brush.g, brush.b, 255);
    SDL_RenderFillRect(r, &sw);
    SDL_SetRenderDrawColor(r, 230, 230, 235, 255);
    SDL_RenderDrawRect(r, &sw);
}

// Right-click context menu.
struct ContextMenu {
    static constexpr int PAD = 8, ITEM_H = 7 * FONT_SCALE + 2 * PAD;
    static constexpr const char* ITEMS[] = {"Add Tileset"};
    static constexpr int COUNT = (int)(sizeof ITEMS / sizeof ITEMS[0]);

    bool open = false;
    int x = 0, y = 0;    // screen position of the top-left corner
    int wx = 0, wy = 0;  // world point that was right-clicked
    int hover = -1;

    int width() const {
        int w = 0;
        for (const char* s : ITEMS) w = SDL_max(w, textWidth(s, FONT_SCALE));
        return w + 2 * PAD + 40;
    }

    void show(int sx, int sy, int worldX, int worldY, int sw, int sh) {
        open = true;
        wx = worldX; wy = worldY;
        x = SDL_min(sx, sw - width());   // keep it on screen
        y = SDL_min(sy, sh - COUNT * ITEM_H);
        hover = -1;
    }

    int itemAt(int sx, int sy) const {
        if (sx < x || sx >= x + width() || sy < y) return -1;
        int i = (sy - y) / ITEM_H;
        return i < COUNT ? i : -1;
    }

    void draw(SDL_Renderer* r) const {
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
};

int main(int, char**) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("SpriteEditor",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!renderer) {
        std::fprintf(stderr, "SDL setup failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Cursor* arrowCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    SDL_Cursor* panCursor   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEALL);
    SDL_Cursor* brushCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    SDL_Cursor* grabCursor  = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    SDL_Cursor* curCursor   = arrowCursor;

    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    Camera cam;
    cam.reset(w, h);

    std::vector<Tileset> tilesets;  // drawn back to front: the last one is on top
    int nextTilesetId = 1;
    ContextMenu menu;
    SDL_Color brushColor = PALETTE[1];

    bool running = true;
    bool spaceHeld = false;
    Uint8 panButton = 0;           // mouse button currently panning, 0 if none
    bool rightDown = false;        // right button held but not (yet) panning
    int rightStartX = 0, rightStartY = 0;
    int paintTarget = -1;          // tileset being painted, -1 if not painting
    int lastPx = 0, lastPy = 0;    // last painted world pixel
    int dragTarget = -1;           // tileset being moved by its title bar, -1 if none
    int dragTileX = 0, dragTileY = 0;    // its world position when the drag (re)started
    int dragMouseX = 0, dragMouseY = 0;  // mouse screen position at that moment
    float wheelAccum = 0;          // collects fractional (touchpad) scrolling until a full step
    Uint64 last = SDL_GetPerformanceCounter();

    // World pixel under a screen point.
    auto worldPixel = [&](int sx, int sy, int& px, int& py) {
        px = (int)std::floor(cam.toWorldX((float)sx));
        py = (int)std::floor(cam.toWorldY((float)sy));
    };

    // Start (or restart, after a zoom) a title-bar drag from the current mouse position.
    auto anchorDrag = [&](int sx, int sy) {
        dragTileX = tilesets[dragTarget].x;
        dragTileY = tilesets[dragTarget].y;
        dragMouseX = sx; dragMouseY = sy;
    };

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                running = false;
                break;

            case SDL_WINDOWEVENT:
                // Keep the view centered on the same spot when the window resizes.
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    int nw, nh;
                    SDL_GetRendererOutputSize(renderer, &nw, &nh);
                    cam.x += (w - nw) / 2.0f / cam.zoom;
                    cam.y += (h - nh) / 2.0f / cam.zoom;
                    w = nw; h = nh;
                    menu.open = false;
                }
                break;

            case SDL_MOUSEBUTTONDOWN: {
                const int mx = e.button.x, my = e.button.y;
                if (menu.open) {
                    // Any click while the menu is open is consumed: run the item or dismiss.
                    if (e.button.button == SDL_BUTTON_LEFT) {
                        int item = menu.itemAt(mx, my);
                        if (item == 0) {
                            // Snap the new tileset's corner to the grid under the click.
                            int gx = (int)(std::floor(menu.wx / GRID_STEP) * GRID_STEP);
                            int gy = (int)(std::floor(menu.wy / GRID_STEP) * GRID_STEP);
                            if (createTileset(renderer, tilesets, nextTilesetId, gx, gy))
                                ++nextTilesetId;
                        }
                        menu.open = false;
                        break;
                    }
                    menu.open = false;  // other buttons dismiss and carry on as usual
                }
                if (panButton) break;

                if (e.button.button == SDL_BUTTON_MIDDLE ||
                    (e.button.button == SDL_BUTTON_LEFT && spaceHeld)) {
                    panButton = e.button.button;
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    rightDown = true;  // becomes a pan once it moves, otherwise opens the menu
                    rightStartX = mx; rightStartY = my;
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    Hit hit = hitTest(tilesets, cam, mx, my);
                    if (hit.index < 0) break;
                    // Clicking anywhere on a window brings it to the front.
                    std::rotate(tilesets.begin() + hit.index, tilesets.begin() + hit.index + 1,
                                tilesets.end());
                    int top = (int)tilesets.size() - 1;
                    if (hit.part == Part::Title) {
                        dragTarget = top;
                        anchorDrag(mx, my);
                    } else if (hit.part == Part::Body) {
                        int px, py;
                        worldPixel(mx, my, px, py);
                        paintTarget = top;
                        tilesets[top].set(px, py, brushColor);
                        lastPx = px; lastPy = py;
                    }
                }
                break;
            }

            case SDL_MOUSEBUTTONUP:
                if (e.button.button == panButton) {
                    panButton = 0;
                    rightDown = false;
                } else if (e.button.button == SDL_BUTTON_RIGHT && rightDown) {
                    rightDown = false;
                    int px, py;
                    worldPixel(e.button.x, e.button.y, px, py);
                    menu.show(e.button.x, e.button.y, px, py, w, h);
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    paintTarget = -1;
                    dragTarget = -1;
                }
                break;

            case SDL_MOUSEMOTION:
                if (rightDown && !panButton && paintTarget < 0 && dragTarget < 0 &&
                    (std::abs(e.motion.x - rightStartX) > DRAG_THRESHOLD ||
                     std::abs(e.motion.y - rightStartY) > DRAG_THRESHOLD)) {
                    panButton = SDL_BUTTON_RIGHT;
                    // Catch up on the movement made before the threshold was crossed.
                    cam.x -= (e.motion.x - rightStartX - e.motion.xrel) / (float)cam.zoom;
                    cam.y -= (e.motion.y - rightStartY - e.motion.yrel) / (float)cam.zoom;
                }
                if (panButton) {
                    cam.x -= e.motion.xrel / (float)cam.zoom;
                    cam.y -= e.motion.yrel / (float)cam.zoom;
                } else if (dragTarget >= 0) {
                    // Follow the mouse, snapping the corner to the grid so tiles stay aligned.
                    float nx = dragTileX + (e.motion.x - dragMouseX) / (float)cam.zoom;
                    float ny = dragTileY + (e.motion.y - dragMouseY) / (float)cam.zoom;
                    tilesets[dragTarget].x = (int)(std::round(nx / GRID_STEP) * GRID_STEP);
                    tilesets[dragTarget].y = (int)(std::round(ny / GRID_STEP) * GRID_STEP);
                } else if (paintTarget >= 0) {
                    int px, py;
                    worldPixel(e.motion.x, e.motion.y, px, py);
                    tilesets[paintTarget].line(lastPx, lastPy, px, py, brushColor);
                    lastPx = px; lastPy = py;
                }
                if (menu.open) menu.hover = menu.itemAt(e.motion.x, e.motion.y);
                break;

            case SDL_MOUSEWHEEL: {
                int mx, my;
                SDL_GetMouseState(&mx, &my);
                float notches = e.wheel.preciseY;
                if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) notches = -notches;
                wheelAccum += notches;
                int steps = (int)wheelAccum;  // truncates toward zero
                if (steps != 0) {
                    wheelAccum -= steps;
                    menu.open = false;
                    cam.zoomAt((float)mx, (float)my, steps);
                    if (paintTarget >= 0) worldPixel(mx, my, lastPx, lastPy);  // no stray line
                    if (dragTarget >= 0) anchorDrag(mx, my);  // old anchor was at the old zoom
                }
                break;
            }

            case SDL_KEYDOWN:
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE:
                    if (menu.open) menu.open = false;
                    else running = false;
                    break;
                case SDLK_SPACE:  spaceHeld = true; break;
                case SDLK_HOME:   cam.reset(w, h); break;
                case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, +1); break;
                case SDLK_MINUS: case SDLK_KP_MINUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, -1); break;
                case SDLK_F11: {
                    bool fs = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    break;
                }
                default:
                    if (e.key.keysym.sym >= SDLK_1 && e.key.keysym.sym <= SDLK_8)
                        brushColor = PALETTE[e.key.keysym.sym - SDLK_1];
                    break;
                }
                break;

            case SDL_KEYUP:
                if (e.key.keysym.sym == SDLK_SPACE) spaceHeld = false;
                break;
            }
        }

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;

        // Arrow-key panning (screen-space speed, so it feels the same at any zoom).
        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        float pan = KEY_PAN_SPEED * dt / cam.zoom;
        if (keys[SDL_SCANCODE_LEFT])  cam.x -= pan;
        if (keys[SDL_SCANCODE_RIGHT]) cam.x += pan;
        if (keys[SDL_SCANCODE_UP])    cam.y -= pan;
        if (keys[SDL_SCANCODE_DOWN])  cam.y += pan;

        // What is under the mouse decides the cursor and the brush preview.
        int mx, my, hoverPx, hoverPy;
        SDL_GetMouseState(&mx, &my);
        worldPixel(mx, my, hoverPx, hoverPy);
        bool idle = !menu.open && !panButton && !spaceHeld && dragTarget < 0 && paintTarget < 0;
        Hit hover = idle ? hitTest(tilesets, cam, mx, my) : Hit{};
        bool overTileset = (idle && hover.part == Part::Body) ||
                           (paintTarget >= 0 && tilesets[paintTarget].contains(hoverPx, hoverPy));
        SDL_Cursor* want = (panButton || spaceHeld || dragTarget >= 0) ? panCursor
                         : hover.part == Part::Title ? grabCursor
                         : overTileset ? brushCursor : arrowCursor;
        if (want != curCursor) { SDL_SetCursor(want); curCursor = want; }
        int activeFrame = dragTarget >= 0 ? dragTarget
                        : hover.part == Part::Title ? hover.index : -1;

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
        SDL_RenderClear(renderer);
        drawGrid(renderer, cam, w, h);
        for (int i = 0; i < (int)tilesets.size(); ++i)
            drawTileset(renderer, cam, tilesets[i], w, h, i == activeFrame);

        if (overTileset) {  // outline the pixel the brush would paint
            SDL_Rect px = worldRect(cam, hoverPx, hoverPy, 1, 1);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, brushColor.r, brushColor.g, brushColor.b, 200);
            if (cam.zoom >= 3) SDL_RenderDrawRect(renderer, &px);
            else               SDL_RenderFillRect(renderer, &px);
        }

        drawHud(renderer, cam.zoom, brushColor);
        if (menu.open) menu.draw(renderer);
        SDL_RenderPresent(renderer);
    }

    for (Tileset& t : tilesets) SDL_DestroyTexture(t.tex);
    SDL_FreeCursor(grabCursor);
    SDL_FreeCursor(brushCursor);
    SDL_FreeCursor(panCursor);
    SDL_FreeCursor(arrowCursor);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
