#include "grid.h"
#include "config.h"
#include <cmath>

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

void drawGrid(SDL_Renderer* r, const Camera& cam, int w, int h, float step) {
    // Fixed world spacing: lines stay put and simply spread apart as you zoom in.
    if (step < 1) step = GRID_STEP;
    while (step * cam.zoom < 4) step *= 2;  // too dense to read: every other line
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
