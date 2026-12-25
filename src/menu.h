// Right-click context menus, and the File / Edit menu bar along the top.
#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include "config.h"

// The menu opened by a right-click: on the empty background (add a window), or with TileEdit on a
// tile of a tileset (change that tile), or on a row of the layers panel (delete or duplicate it).
// A click on a layer's overlay swatch opens it as a palette instead: a grid of colors, no items.
struct ContextMenu {
    enum class Action { None, AddTileset, AddTileMap, AddViewer, CopyTile, PasteTile, RotateTile, MirrorTile,
                        DuplicateLayer, DeleteLayer };
    struct Item { const char* label; Action action; bool enabled; const char* shortcut = ""; };

    static constexpr int PAD = 8, ITEM_H = TEXT_H + 2 * PAD;

    bool open = false;
    int x = 0, y = 0;    // screen position of the top-left corner
    int wx = 0, wy = 0;  // world point that was right-clicked
    int tilesetId = 0, tile = -1;  // tile menu: the tile that was right-clicked
    int hover = -1;
    std::vector<Item> items;

    static constexpr int PALETTE_COLS = 4, CELL = 28, SWATCH = 20;  // palette: CELL px per color
    bool palette = false;     // showing PALETTE: itemAt and hover are then indices into it
    SDL_Color current{};      // the color marked in it

    int width() const;
    int height() const;
    // Open at screen point (sx, sy), kept inside the sw x sh screen.
    void showCanvas(int sx, int sy, int worldX, int worldY, int sw, int sh);
    // `canPaste`: whether a copied tile fits this one (Paste is dimmed otherwise).
    void showTile(int sx, int sy, int tileset, int index, bool canPaste, int sw, int sh);
    void showLayer(int sx, int sy, int sw, int sh);  // its actions apply to the current selection
    // The palette, to choose the current selection's overlay color, now `color`.
    void showOverlay(int sx, int sy, SDL_Color color, int sw, int sh);
    int itemAt(int sx, int sy) const;
    void draw(SDL_Renderer* r) const;

private:
    void place(int sx, int sy, int sw, int sh);
};

// What an item of the menu bar does.
enum class MenuAction { None, New, Open, Save, SaveAs, Export, ExportTo, OpenRecent, Quit, Undo, Redo };

// Application menu bar along the top edge of the screen, above everything else: File and Edit.
// Pressing a title opens its menu; releasing the button on an item runs it, so both click-click
// and press-drag-release work. Under its items, File lists the recent projects, if any, below a
// "Recent Projects" heading.
struct MenuBar {
    static constexpr int PAD = 10;                      // screen pixels, either side of a title
    static constexpr int ITEM_H = TEXT_H + 2 * 8;
    static constexpr int MENU_COUNT = 2, MAX_ITEMS = 7;
    static constexpr int FILE_MENU = 0;                 // the menu with the recent projects
    static constexpr int NAME_MAX_W = 260, FOLDER_MAX_W = 360;  // longer ones are shortened
    struct Item { const char* label; const char* shortcut; MenuAction action; };
    struct Menu { const char* title; int count; Item items[MAX_ITEMS]; };
    static constexpr Menu MENUS[MENU_COUNT] = {
        {"File", 7, {{"New", "Ctrl+N", MenuAction::New},
                     {"Open...", "Ctrl+O", MenuAction::Open},
                     {"Save", "Ctrl+S", MenuAction::Save},
                     {"Save As...", "Ctrl+Shift+S", MenuAction::SaveAs},
                     {"Export Tilesets as PNG", "Ctrl+E", MenuAction::Export},
                     {"Export Tilesets To...", "Ctrl+Shift+E", MenuAction::ExportTo},
                     {"Quit", "Alt+F4", MenuAction::Quit}}},
        {"Edit", 2, {{"Undo", "Ctrl+Z", MenuAction::Undo},
                     {"Redo", "Ctrl+Y", MenuAction::Redo}}},
    };

    int open = -1;  // index of the menu shown, -1 if none
    std::vector<std::string> recent;  // recent project files (UTF-8 paths), latest first

    bool isOpen() const { return open >= 0; }
    void close() { open = -1; }

    static bool contains(int sy) { return sy >= 0 && sy < MENU_BAR_H; }
    static SDL_Rect titleRect(int menu);
    // Index of the title under screen point (sx, sy), -1 if none.
    static int titleAt(int sx, int sy);
    // Rows of the open menu: its items, then the heading and the recent projects.
    int rowCount() const;
    // The open menu's box, and the index of its row under screen point (sx, sy), -1 if none.
    SDL_Rect box() const;
    int itemAt(int sx, int sy) const;
    // The action of that row, None if there is none (or it is the heading).
    MenuAction actionAt(int sx, int sy) const;
    // Index in `recent` of the project on that row, -1 if none.
    int recentAt(int sx, int sy) const;

    // (mx, my): the mouse, for highlights, when `hover` allows them. Undo and Redo are dimmed
    // when there is nothing to undo or redo.
    void draw(SDL_Renderer* r, int sw, int mx, int my, bool hover, bool canUndo, bool canRedo) const;
};
