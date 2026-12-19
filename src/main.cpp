// Canvas tool: infinite grid background with pan and zoom.
// Controls:
//   Pan:   middle-drag, right-drag, or hold Space + left-drag; arrow keys
//   Zoom:  mouse wheel (zooms around the cursor); +/- keys (around screen center)
//   Home:  reset view        F11: toggle fullscreen        Esc: quit
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cmath>
#include <cstdio>

constexpr float MIN_ZOOM      = 0.05f;
constexpr float MAX_ZOOM      = 64.0f;
constexpr float ZOOM_STEP     = 1.15f;  // per wheel notch / key press
constexpr float BASE_STEP     = 16.0f;  // minor grid spacing in world units at zoom 1
constexpr int   MAJOR_EVERY   = 8;      // a major line every N minor lines
constexpr float MIN_LINE_GAP  = 12.0f;  // minor lines never get closer than this on screen (px)
constexpr float KEY_PAN_SPEED = 800.0f; // screen px per second

// Camera: (x, y) is the world point shown at the screen's top-left corner.
struct Camera {
    float x = 0, y = 0, zoom = 1;

    float toScreenX(float wx) const { return (wx - x) * zoom; }
    float toScreenY(float wy) const { return (wy - y) * zoom; }
    float toWorldX(float sx)  const { return sx / zoom + x; }
    float toWorldY(float sy)  const { return sy / zoom + y; }

    // Zoom by `factor`, keeping the world point under screen (sx, sy) fixed.
    void zoomAt(float sx, float sy, float factor) {
        float wx = toWorldX(sx), wy = toWorldY(sy);
        zoom = SDL_clamp(zoom * factor, MIN_ZOOM, MAX_ZOOM);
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

// Pick a power-of-two multiple of BASE_STEP so minor lines stay readable at any zoom.
static float gridStep(float zoom) {
    float step = BASE_STEP;
    while (step * zoom < MIN_LINE_GAP) step *= 2;
    while (step > 1 && (step / 2) * zoom >= MIN_LINE_GAP) step /= 2;
    return step;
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
    float step = gridStep(cam.zoom);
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

int main(int, char**) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("Canvas",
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

    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    Camera cam;
    cam.reset(w, h);

    bool running = true;
    bool panning = false;
    bool spaceHeld = false;
    Uint64 last = SDL_GetPerformanceCounter();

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
                }
                break;

            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_MIDDLE || e.button.button == SDL_BUTTON_RIGHT ||
                    (e.button.button == SDL_BUTTON_LEFT && spaceHeld)) {
                    panning = true;
                    SDL_SetCursor(panCursor);
                }
                break;

            case SDL_MOUSEBUTTONUP:
                if (panning) {
                    Uint32 held = SDL_GetMouseState(nullptr, nullptr);
                    bool anyPanButton = (held & (SDL_BUTTON_MMASK | SDL_BUTTON_RMASK)) ||
                                        ((held & SDL_BUTTON_LMASK) && spaceHeld);
                    if (!anyPanButton) {
                        panning = false;
                        SDL_SetCursor(arrowCursor);
                    }
                }
                break;

            case SDL_MOUSEMOTION:
                if (panning) {
                    cam.x -= e.motion.xrel / cam.zoom;
                    cam.y -= e.motion.yrel / cam.zoom;
                }
                break;

            case SDL_MOUSEWHEEL: {
                int mx, my;
                SDL_GetMouseState(&mx, &my);
                float notches = e.wheel.preciseY;
                if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) notches = -notches;
                cam.zoomAt((float)mx, (float)my, std::pow(ZOOM_STEP, notches));
                break;
            }

            case SDL_KEYDOWN:
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: running = false; break;
                case SDLK_SPACE:  spaceHeld = true; break;
                case SDLK_HOME:   cam.reset(w, h); break;
                case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, ZOOM_STEP); break;
                case SDLK_MINUS: case SDLK_KP_MINUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, 1 / ZOOM_STEP); break;
                case SDLK_F11: {
                    bool fs = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    break;
                }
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

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
        SDL_RenderClear(renderer);
        drawGrid(renderer, cam, w, h);
        SDL_RenderPresent(renderer);
    }

    SDL_FreeCursor(panCursor);
    SDL_FreeCursor(arrowCursor);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
