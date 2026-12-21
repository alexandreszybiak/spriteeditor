// UI text for the HUD, menus and dialogs, drawn with a TrueType system font (Segoe UI).
#pragma once
#include <SDL.h>

// Load the font and bake its printable ASCII glyphs into a texture. Call once after creating
// the renderer; false (with a message on stderr) if no font could be loaded.
bool initText(SDL_Renderer* r);
void quitText();

// Width in screen pixels of `text`.
int textWidth(const char* text);

// Draw `text` in the current draw color. (x, y) is the top-left of its capital letters, which
// are TEXT_H pixels tall; descenders go below that. Characters outside printable ASCII are skipped.
void drawText(SDL_Renderer* r, const char* text, int x, int y);
