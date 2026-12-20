// Infinite background grid with world axes.
#pragma once
#include <SDL.h>
#include "camera.h"

void drawGrid(SDL_Renderer* r, const Camera& cam, int w, int h);
