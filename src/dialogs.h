// Modal dialogs: New Tileset, New TileMap / New AnimationViewer, Delete Tileset / TileMap,
// Resize Tileset / TileMap, Quit.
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
    int wx = 0, wy = 0;  // world point clicked; the new tileset's corner snaps to its tile there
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

// Modal "New TileMap" dialog: pick the existing tileset whose tiles the new tilemap will use, and
// the tilemap's width and height in cells.
// Also serves as "New AnimationViewer", which asks for the tileset only (a viewer is one tile).
struct NewTileMapDialog {
    enum class Action { None, Create, Cancel };
    enum Button { NO_BUTTON = -1, CREATE = 0, CANCEL = 1 };
    struct Entry { int id, tile, cols, rows; std::string name; };
    static constexpr int FIELDS = 2;  // 0: width (cells), 1: height (cells); TileMap only
    static constexpr const char* LABELS[FIELDS] = {"Width", "Height"};
    static constexpr int MAX_DIGITS = 3;
    // Layout, in screen pixels.
    static constexpr int W = 400, PAD = 16, LABEL_H = 28, ROW_H = 30, VISIBLE = 8, SCROLLBAR_W = 6;
    static constexpr int FIELD_ROW = 40, LABEL_W = 154, FIELD_W = 88, FIELD_H = 30, INFO_H = 24;
    static constexpr int BTN_W = 104, BTN_H = 32;

    bool open = false;
    bool viewer = false;         // creates an AnimationViewer instead of a TileMap
    int wx = 0, wy = 0;          // world point clicked; the new window's corner snaps to its tile there
    std::vector<Entry> entries;  // the tilesets, by id; taken when shown (the dialog is modal)
    int selected = -1;           // index into entries, -1 when there are none
    int scroll = 0;              // first visible entry
    int lastId = 0;              // tileset picked last time: preselected on the next opening
    int hover = NO_BUTTON;
    // TileMap size fields: typed digits go to the focused one (Tab switches).
    char text[FIELDS][MAX_DIGITS + 1] = {"16", "16"};  // kept between openings
    int focus = 0;
    bool replace = true;  // focused text is selected: the next digit typed replaces it

    struct Layout { SDL_Rect box, title, label, list, field[FIELDS], info, button[2]; };
    Layout layout(int sw, int sh) const;  // the size fields and info line only for a TileMap

    // `forViewer`: the tileset is for a new AnimationViewer rather than a new TileMap.
    void show(int worldX, int worldY, const std::vector<Tileset>& sets, bool forViewer);
    void close();

    const Entry& chosen() const { return entries[selected]; }  // valid after Action::Create
    int value(int i) const { return SDL_atoi(text[i]); }       // TileMap width / height in cells

    // Writes the resulting size, or what is wrong, into `msg`; returns whether it can be created.
    bool check(char* msg, size_t n) const;
    bool valid() const { char msg[64]; return check(msg, sizeof msg); }

    void reveal();  // scroll so the selected entry is visible
    void select(int i);
    void scrollBy(int rows);
    void focusField(int i) { focus = (i + FIELDS) % FIELDS; replace = true; }
    Action confirm();
    void onText(const char* s);
    Action onKey(SDL_Keycode key, Uint16 mod);
    int rowAt(int sx, int sy, int sw, int sh) const;
    int buttonAt(int sx, int sy, int sw, int sh) const;
    // `clicks` is SDL's click count: a double-click on an entry creates the tilemap.
    Action onClick(int sx, int sy, int sw, int sh, int clicks);
    void draw(SDL_Renderer* r, int sw, int sh) const;
};

// Modal "Delete Tileset" / "Delete TileMap" dialog: asks before deleting a tileset, with every
// tilemap and animation viewer that uses it, or a tilemap (Enter / Delete: delete, Esc: cancel).
struct DeleteDialog {
    enum class Action { None, Delete, Cancel };
    enum Button { NO_BUTTON = -1, CONFIRM = 0, CANCEL = 1 };
    // Layout, in screen pixels.
    static constexpr int W = 520, PAD = 16, LINE_H = 28, BTN_W = 104, BTN_H = 32;

    bool open = false;
    bool map = false;       // deletes a tilemap rather than a tileset
    int id = 0;             // the id of the window to delete
    std::string name;       // its name, and for a tileset how many windows go with it
    int maps = 0, viewers = 0;  // (taken when shown)
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, line[2], button[2]; };
    static Layout layout(int sw, int sh);

    void show(const std::vector<Tileset>& sets, int index);
    void close() { open = false; }

    Action onKey(SDL_Keycode key);
    int buttonAt(int sx, int sy, int sw, int sh) const;
    Action onClick(int sx, int sy, int sw, int sh);
    void draw(SDL_Renderer* r, int sw, int sh) const;
};

// Modal "Resize Tileset" / "Resize TileMap" dialog: shown when a resize by the frame would crop
// content (tiles with pixels, cells showing a tile, or tiles that tilemaps and viewers show).
// Enter: resize, Esc: cancel.
struct ResizeDialog {
    enum class Action { None, Resize, Cancel };
    enum Button { NO_BUTTON = -1, CONFIRM = 0, CANCEL = 1 };
    // Layout, in screen pixels.
    static constexpr int W = 560, PAD = 16, LINE_H = 28, BTN_W = 104, BTN_H = 32;

    bool open = false;
    bool map = false;            // resizes a tilemap rather than a tileset
    int id = 0;                  // the id of the window to resize
    std::string name;            // its name (taken when shown)
    int oldCols = 0, oldRows = 0;
    int x = 0, y = 0, cols = 0, rows = 0;  // the new top-left corner (world px) and size (tiles)
    int lostTiles = 0, lostCells = 0;      // what is lost, as resizeLoss counts it
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, line[3], button[2]; };
    static Layout layout(int sw, int sh);

    void show(const Tileset& t, int newX, int newY, int newCols, int newRows, int tiles, int cells);
    void close() { open = false; }

    Action onKey(SDL_Keycode key);
    int buttonAt(int sx, int sy, int sw, int sh) const;
    Action onClick(int sx, int sy, int sw, int sh);
    void draw(SDL_Renderer* r, int sw, int sh) const;
};

// Modal dialog shown when quitting, or leaving the project for a new or another one, with
// unsaved changes: save first (Enter), go on without saving, or go back to editing (Esc).
struct QuitDialog {
    enum class Reason { Quit, New, Open };  // what the user asked for
    enum class Action { None, Save, Discard, Cancel };
    enum Button { NO_BUTTON = -1, SAVE = 0, DISCARD = 1, CANCEL = 2 };
    // Layout, in screen pixels.
    static constexpr int W = 480, PAD = 16, LINE_H = 28, BTN_W = 120, BTN_H = 32;

    bool open = false;
    Reason reason = Reason::Quit;
    int hover = NO_BUTTON;

    struct Layout { SDL_Rect box, title, line[2], button[3]; };
    static Layout layout(int sw, int sh);

    void show(Reason why) { open = true; reason = why; hover = NO_BUTTON; }
    void close() { open = false; }

    Action onKey(SDL_Keycode key);
    int buttonAt(int sx, int sy, int sw, int sh) const;
    Action onClick(int sx, int sy, int sw, int sh);
    void draw(SDL_Renderer* r, int sw, int sh) const;
};
