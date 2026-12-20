// World <-> screen transform with integer zoom.
#pragma once
#include <SDL.h>
#include "config.h"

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
