// Modal dialogs: New Tileset, and New TileMap / New AnimationViewer.
#pragma once
#include <SDL.h>
#include <cstddef>
#include <string>
#include <vector>
#include "config.h"

struct Tileset;

// Modal "New Tileset" dialog: asks for the tile size and the tileset size in tiles.
struct NewTilesetDialog {
    enum class Action { None, Create, Cancel };
    enum Button { NO_BUTTON = -1, CREATE = 0, CANCEL = 1 };
    static constexpr int FIELDS = 3;  // 0: tile size (px), 1: width (tiles), 2: height (tiles)
    static constexpr const char* LABELS[FIELDS] = {"Tile size", "Width", "Height"};
    static constexpr const char* UNITS[FIELDS]  = {"px", "tiles", "tiles"};
    static constexpr int MAX_VAL[FIELDS] = {MAX_TILE_SIZE, MAX_TILES, MAX_TILES};
    static constexpr int MAX_DIGITS = 3;
    // Layout, in screen pixels.
    static constexpr int W = 400, PAD = 16, ROW = 40, LABEL_W = 154;
    static constexpr int FIELD_W = 88, FIELD_H = 30, INFO_H = 24, BTN_W = 104, BTN_H = 32;

    bool open = false;
    int wx = 0, wy = 0;  // world point where the new tileset's top-left corner goes
    char text[FIELDS][MAX_DIGITS + 1] = {"8", "4", "8"};  // kept between openings
    int focus = 0;
    bool replace = true;  // focused text is selected: the next digit typed replaces it
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, field[FIELDS], info, button[2]; };
    static Layout layout(int sw, int sh);

    void show(int worldX, int worldY);
    void close();

    int value(int i) const { return SDL_atoi(text[i]); }

    // Writes the resulting size, or what is wrong, into `msg`; returns whether it can be created.
    bool check(char* msg, size_t n) const;
    bool valid() const { char msg[64]; return check(msg, sizeof msg); }

    void focusField(int i) { focus = (i + FIELDS) % FIELDS; replace = true; }

    void onText(const char* s);
    Action onKey(SDL_Keycode key, Uint16 mod);
    int buttonAt(int sx, int sy, int sw, int sh) const;
    Action onClick(int sx, int sy, int sw, int sh);
    void draw(SDL_Renderer* r, int sw, int sh) const;
};

// Modal "New TileMap" dialog: pick the existing tileset whose tiles the new tilemap will use.
// Also serves as "New AnimationViewer", which asks for the tileset the same way.
struct NewTileMapDialog {
    enum class Action { None, Create, Cancel };
    enum Button { NO_BUTTON = -1, CREATE = 0, CANCEL = 1 };
    struct Entry { int id, tile, cols, rows; std::string name; };
    // Layout, in screen pixels.
    static constexpr int W = 400, PAD = 16, LABEL_H = 28, ROW_H = 30, VISIBLE = 8, SCROLLBAR_W = 6;
    static constexpr int BTN_W = 104, BTN_H = 32;

    bool open = false;
    bool viewer = false;         // creates an AnimationViewer instead of a TileMap
    int wx = 0, wy = 0;          // world point where the new window's top-left corner goes
    std::vector<Entry> entries;  // the tilesets, by id; taken when shown (the dialog is modal)
    int selected = -1;           // index into entries, -1 when there are none
    int scroll = 0;              // first visible entry
    int lastId = 0;              // tileset picked last time: preselected on the next opening
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, label, list, button[2]; };
    static Layout layout(int sw, int sh);

    // `forViewer`: the tileset is for a new AnimationViewer rather than a new TileMap.
    void show(int worldX, int worldY, const std::vector<Tileset>& sets, bool forViewer);
    void close() { open = false; }

    const Entry& chosen() const { return entries[selected]; }  // valid after Action::Create

    void reveal();  // scroll so the selected entry is visible
    void select(int i);
    void scrollBy(int rows);
    Action confirm();
    Action onKey(SDL_Keycode key);
    int rowAt(int sx, int sy, int sw, int sh) const;
    int buttonAt(int sx, int sy, int sw, int sh) const;
    // `clicks` is SDL's click count: a double-click on an entry creates the tilemap.
    Action onClick(int sx, int sy, int sw, int sh, int clicks);
    void draw(SDL_Renderer* r, int sw, int sh) const;
};
