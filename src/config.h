// Constants shared across the editor: limits, sizes and colors.
#pragma once
#include <SDL.h>

constexpr int   MIN_ZOOM       = 1;
constexpr int   MAX_ZOOM       = 16;
constexpr float GRID_STEP      = 16.0f;  // minor grid spacing in world units (fixed at every zoom)
constexpr int   MAJOR_EVERY    = 8;      // a major line every N minor lines
constexpr float KEY_PAN_SPEED  = 800.0f; // screen px per second
constexpr int   MAX_TILE_SIZE  = 256;    // New Tileset dialog limits
constexpr int   MAX_TILES      = 256;    // per side
constexpr int   MAX_TILESET_PX = 4096;   // per side, so the texture fits on any GPU
constexpr int   MAX_FRAMES     = 999;    // per AnimationViewer
constexpr float ANIM_FPS       = 8.0f;   // AnimationViewer playback speed, frames per second
constexpr int   MAX_UNDO       = 200;    // changes Ctrl+Z can take back
constexpr size_t MAX_UNDO_BYTES = 512u << 20;  // memory the undo history may hold (pixels, cells)
constexpr int   DRAG_THRESHOLD = 4;      // right-button movement (px) before a click becomes a pan
constexpr int   TEXT_H         = 10;     // UI text: height in screen px of its capital letters
constexpr int   MENU_BAR_H     = 26;     // File / Edit menu bar along the top; the panels start below it
// Tileset window frame, in screen pixels (stays the same size at every zoom).
constexpr int   FRAME_BORDER   = 4;      // left, right and bottom edges
constexpr int   TITLE_H        = 24;     // top bar: drag it to move the tileset
constexpr SDL_Color FRAME_COLOR        = { 58,  96, 168, 255};
constexpr SDL_Color FRAME_COLOR_ACTIVE = { 84, 130, 214, 255};  // hovered or being dragged
constexpr SDL_Color MAP_FRAME_COLOR        = { 50, 136,  72, 255};  // TileMap windows
constexpr SDL_Color MAP_FRAME_COLOR_ACTIVE = { 72, 176, 100, 255};
constexpr SDL_Color ANIM_FRAME_COLOR        = {168,  52,  52, 255};  // AnimationViewer windows
constexpr SDL_Color ANIM_FRAME_COLOR_ACTIVE = {214,  76,  76, 255};
constexpr SDL_Color COVERED_FRAME_COLOR = { 92,  92, 100, 255};  // frame parts under another window
constexpr SDL_Color ERASE_COLOR       ={  0,   0,   0,   0};  // what the eraser paints
constexpr SDL_Color SELECT_COLOR       = {255, 140, 220, 255};  // outline of the selected window
constexpr SDL_Color TILE_PICK_COLOR    = {250, 200,  70, 255};  // outline of the picked tile

constexpr SDL_Color PALETTE[8] = {
    {  0,   0,   0, 255}, {255, 255, 255, 255}, {220,  60,  60, 255}, {240, 150,  50, 255},
    {240, 220,  70, 255}, { 80, 190,  90, 255}, { 70, 120, 220, 255}, {150,  80, 200, 255},
};
constexpr int PALETTE_SIZE = (int)(sizeof PALETTE / sizeof PALETTE[0]);
