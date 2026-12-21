// Infinite background grid with world axes.
#pragma once
#include <SDL.h>
#include "camera.h"

// Minor lines every `step` world pixels (spaced wider while they would be under 4 screen
// pixels apart), a major line every MAJOR_EVERY of them.
void drawGrid(SDL_Renderer* r, const Camera& cam, int w, int h, float step);
