// Tiny 5x7 bitmap font for the HUD, menus and dialogs.
#pragma once
#include <SDL.h>

// Width in screen pixels of `text` drawn at `scale`.
int textWidth(const char* text, int scale);

// Draw `text` with its top-left at (x, y) in the current draw color; each font pixel is `scale` px.
void drawText(SDL_Renderer* r, const char* text, int x, int y, int scale);
