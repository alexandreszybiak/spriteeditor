// Right-click context menu.
#pragma once
#include <SDL.h>
#include "config.h"

struct ContextMenu {
    static constexpr int PAD = 8, ITEM_H = 7 * FONT_SCALE + 2 * PAD;
    static constexpr const char* ITEMS[] = {"Add Tileset", "Add TileMap", "Add AnimationViewer"};
    static constexpr int COUNT = (int)(sizeof ITEMS / sizeof ITEMS[0]);

    bool open = false;
    int x = 0, y = 0;    // screen position of the top-left corner
    int wx = 0, wy = 0;  // world point that was right-clicked
    int hover = -1;

    int width() const;
    void show(int sx, int sy, int worldX, int worldY, int sw, int sh);
    int itemAt(int sx, int sy) const;
    void draw(SDL_Renderer* r) const;
};
