// SpriteEditor: infinite grid canvas with pan, zoom and pixel tilesets you can paint in.
// Controls:
//   Menus:   File (New, Open, Save, Save As, Export, Quit, recent projects) and Edit (Undo, Redo) in the menu bar along the top edge;
//            click a title, then an item, or press, drag and release. Esc or a click elsewhere
//            closes the menu
//   Pan:     middle-drag, right-drag, or hold Space + left-drag; arrow keys
//   Zoom:    integer levels 1x-16x; mouse wheel (around the cursor); +/- keys (around screen center)
//   Pick:    Alt + left-click on a window's content: with brush, eraser or paint
//            bucket, the brush color becomes the color shown there (the topmost non-transparent
//            pixel, through transparent pixels and empty cells); with tile edit, the picked
//            tile becomes the tileset tile under it, or the tile a tilemap cell or animation
//            viewer shows, through empty cells to the windows beneath (nothing happens where
//            there is nothing to pick; other tools ignore Alt)
//   Tile menu: with tile edit, right-click (without dragging) on a tile of a tileset picks it and
//            opens a menu acting on it: Copy, Paste (replaces its pixels with the copied tile's;
//            dimmed until a tile of the same size is copied), Rotate (90 degrees clockwise) and
//            Mirror (left to right). Without the menu, Ctrl+C copies the picked tile (the one
//            outlined), Ctrl+V pastes over it and R rotates it
//   Menu:    right-click (without dragging) on the empty background, outside every window
//            (frames included) > Add Tileset, which asks for the tile size and the tileset
//            size in tiles (Tab / click: next field, Up/Down: +-1, Enter: create, Esc: cancel)
//            right-click > Add TileMap, which asks which existing tileset the tilemap uses
//            (Up/Down or click: select, double-click / Enter: create, Esc: cancel) and its
//            width and height in cells (type digits; Tab / click: next field)
//            right-click > Add AnimationViewer, which asks for a tileset the same way; the viewer
//            (red frame) is one tile of that tileset in size and shows the tile of its current
//            frame. While selected, the details panel shows its buttons: previous frame, play
//            (loops through the frames at ANIM_FPS), stop (stays on the frame shown), next frame
//            (previous / next wrap around), + (adds an empty frame after the current one and
//            shows it), and the frame counter. Previous, next and + stop playback. A tap of
//            Space (pressed and released without panning) stops every viewer if any is
//            playing, else plays them all
//   Details: panel along the bottom edge, between the toolbox and the layers panel: the current
//            selection's kind, name, size, tile size, position and the tileset it uses. For an
//            animation viewer, its buttons (above) and a thumbnail of every frame with the
//            tile index it shows under it ("-": empty); the mouse wheel scrolls them. Click a
//            thumbnail to show that frame (stops playback). Click its index, or double-click
//            the thumbnail, to type a tile index: digits (blank: empty frame; past the
//            tileset's last tile: its last tile), Up/Down +-1, Enter or a click elsewhere
//            saves, Tab / Shift+Tab saves and edits the next / previous frame, Esc cancels
//   Tools:   toolbox on the left edge; V: select / move, B: brush, E: eraser, T: tile edit, O: offset,
//            F: paint bucket, W: magic wand. The property bar along the top shows the current tool and its
//            options, kept between runs in %APPDATA%\SpriteEditor\settings.ini
//   View:    G hides or shows the grids (world and tile), window frames and the
//            selection outlines, to see the pixels alone
//   Select:  with select / move, left-click a window's title bar or its pixels to make it the
//            current selection; clicks on transparent pixels go through to the windows
//            underneath, on nothing deselect.
//            With any tool, a left-click on a window's frame (title bar or border) selects it
//   Move:    only with select / move: left-drag a window by its title bar or its pixels (same
//            rule as Select for which window) to move it; it keeps its place in the layer order.
//            With Snap checked in the property bar (the default), its corner snaps to multiples
//            of its tile size; unchecked, it moves by single pixels
//   Resize:  with any tool, left-drag the left, right or bottom border of a tileset or tilemap,
//            or the top edge of its title bar (or just outside the frame; near a corner, both
//            edges) to resize it by whole tiles.
//            Its content stays in place in the world: what falls outside is cropped (shown in
//            red while dragging), new space is empty. Esc cancels the drag. If anything would be
//            lost (tiles with pixels, cells showing a tile, or tilemap cells / viewer frames
//            showing a cropped tileset tile) a dialog asks first (Enter: resize, Esc: cancel).
//            Tilemaps and viewers keep showing the same tiles of a resized tileset
//   Grid:    steps by the selected window's tile size (16 with nothing selected)
//   Layers:  panel on the right edge lists every tileset and tilemap, front to back, with the
//            current selection highlighted; click a row to select it, mouse wheel to scroll.
//            Drag a row up or down and drop it between two others to change the layer order.
//            F2 renames the current selection in its row (Enter / click elsewhere: save,
//            Esc: cancel; letters, digits, space and '-').
//            The trash button in its header deletes the current selection. A tileset or tilemap
//            asks first (Enter: delete, Esc: cancel); a tileset takes with it every tilemap and animation
//            viewer that uses it
//            The swatch at the end of each row is the layer's overlay color, which its drawing is
//            multiplied with (its pixels stay as they are; white, the default, changes nothing).
//            Click it to select the layer and choose another from the palette (Esc: cancel)
//            Right-click a row to select it and open a menu: Delete (as the trash button) and
//            Duplicate, also Ctrl+J for the current selection: the copy goes in the first free
//            space to its right, just above it in the layer order, and becomes the current
//            selection. A copied tilemap or viewer uses the same tileset as the original; those
//            using a copied tileset keep using the original
//   Colors:  palette below the tools in the toolbox: click a swatch, or press 1-8
//   Paint:   left-drag inside the current selection (brush paints, eraser clears to transparent);
//            inside a tilemap, paints the tileset tile each cell shows (empty cells are skipped).
//            The selection can be painted even where other windows cover it; another window
//            only where no other window overlaps it, which makes it the current selection
//   Line:    with the brush or eraser, hold Shift when pressing the button: the drag previews a
//            straight line from there to the mouse (translucent white for the eraser), painted or
//            erased on release. Esc cancels it. Same rules as Paint
//   Fill:    left-click with the paint bucket gives the brush color to the pixels the same color
//            as the one clicked (all fully transparent pixels count as one color): with
//            Contiguous checked in the property bar (the default), those connected to it up,
//            down, left or right; unchecked, every one of them. The scope radio buttons say
//            where: Tile, within the tile (or tilemap cell) clicked; TileSet (the default),
//            within the window clicked; All, every pixel of that color in every tileset
//            (Contiguous is then disabled). Inside a tilemap it fills the pixels shown, painting
//            the tiles under them (empty cells stop it). Same rule as Paint for which window it
//            acts on
//   Wand:    left-click with the magic wand selects the pixels the paint bucket would fill, with
//            the same options (the two tools share them), in place of those selected before. A
//            moving dashed outline shows them, in every window that shows those pixels. Delete
//            or Backspace, with any tool, makes them transparent. Ctrl+D (with any tool),
//            Esc, or a click with the wand on the background, deselects them. Resizing their
//            tileset does too
//   Tiles:   with tile edit, left-click a tile in a tileset to pick it, then left-drag inside a
//            tilemap that uses that tileset to place it (same rule as Paint: the selected
//            tilemap even where covered, another only where nothing overlaps it), or click an
//            animation viewer that uses it to set its current frame to that tile. Hold Shift when
//            pressing the button to empty the cells of a tilemap instead (any tilemap, whichever
//            tile is picked, if any)
//   Offset:  left-drag inside a tile of a tileset to shift that tile's pixels with the mouse,
//            wrapping around within the tile; the rest of the tileset is untouched (same rule
//            as Paint for which tileset it acts on)
//   Undo:    Ctrl+Z takes back the last change to the windows (painting, filling, tiles placed,
//            moving, resizing, adding, deleting, renaming, reordering, viewer frames added or
//            edited); a stroke or drag is one change. Ctrl+Y or Ctrl+Shift+Z redoes it. Up to MAX_UNDO
//            changes; the view, selections, tools and colors are not undone
//   New:     Ctrl+N starts an empty project; with unsaved changes a dialog asks first, as for
//            Quit. It has no file yet: its first save asks for one, as Save As does
//   Open:    Ctrl+O asks for a project file and opens it in place of the current project; with
//            unsaved changes a dialog asks first, as for Quit. The File menu lists the last
//            projects opened or saved; click one to open it (one whose file is gone is
//            taken off the list)
//   Save:    Ctrl+S saves the view (center and zoom) and every tileset and tilemap (content,
//            name, position, order) to the project's file, overwriting the last save. A
//            project without a file yet asks for one, as Save As does. Ctrl+Shift+S (Save As)
//            asks for another file, which becomes the project's. The app always starts on
//            an empty project
//   Export:  Ctrl+E writes every tileset to a folder as <name>.png (its own pixels: no overlay
//            color). The first time it asks for the folder, which is remembered for each
//            project, also between runs once the project has a file; after that it replaces the
//            files there at once. Ctrl+Shift+E (Export Tilesets To) asks for another folder
//   Quit:    File > Quit, or closing the window (Alt+F4). With unsaved changes (to the
//            windows; the view does not count) a dialog asks first: Save (Enter) saves then
//            quits, Discard quits without saving, Cancel (Esc) goes back to editing
//   Home:   reset view        F11: toggle fullscreen
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "camera.h"
#include "config.h"
#include "details_panel.h"
#include "dialogs.h"
#include "export.h"
#include "file_dialog.h"
#include "grid.h"
#include "history.h"
#include "layers_panel.h"
#include "menu.h"
#include "pixel_selection.h"
#include "save.h"
#include "settings.h"
#include "text.h"
#include "tileset.h"
#include "toolbox.h"
#include "window_view.h"

int main(int, char**) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("SpriteEditor",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!renderer) {
        std::fprintf(stderr, "SDL setup failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    if (!initText(renderer)) {
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Cursor* arrowCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    SDL_Cursor* panCursor   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEALL);
    SDL_Cursor* brushCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    SDL_Cursor* grabCursor  = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    SDL_Cursor* noCursor    = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NO);
    SDL_Cursor* sizeWECursor   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEWE);
    SDL_Cursor* sizeNSCursor   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENS);
    SDL_Cursor* sizeNWSECursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENWSE);
    SDL_Cursor* sizeNESWCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENESW);
    // The cursor for resizing by `edges` (Edge bits).
    auto resizeCursor = [&](int edges) {
        const bool vertical = edges & (EDGE_TOP | EDGE_BOTTOM);
        const bool horizontal = edges & (EDGE_LEFT | EDGE_RIGHT);
        if (vertical && horizontal)  // a corner: top-left and bottom-right share a diagonal
            return !(edges & EDGE_TOP) == !(edges & EDGE_LEFT) ? sizeNWSECursor : sizeNESWCursor;
        return vertical ? sizeNSCursor : sizeWECursor;
    };
    SDL_Cursor* curCursor   = arrowCursor;

    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    Camera cam;
    cam.reset(w, h);

    std::vector<Tileset> tilesets;  // tilesets and tilemaps, back to front: the last is on top
    int nextTilesetId = 1;
    int nextTileMapId = 1;
    int nextViewerId = 1;  // AnimationViewer windows
    // Property bar options and the recent project files, kept in AppData between runs (saved
    // whenever one changes).
    ToolSettings toolSettings = loadToolSettings();
    std::string projectFile;  // what Save writes; empty for a new project: it asks
    std::string exportFolder;  // where Export writes the PNGs; empty until chosen: it asks
    SavedView savedView;
    auto applyView = [&] {  // put the saved center point, if any, at the screen center
        if (savedView.zoom <= 0) { cam.reset(w, h); return; }
        cam.zoom = savedView.zoom;
        cam.x = savedView.centerX - w / 2.0f / cam.zoom;
        cam.y = savedView.centerY - h / 2.0f / cam.zoom;
    };
    const char* status = nullptr;  // HUD message after a save, nullptr when none is shown
    bool statusError = false;
    Uint32 statusUntil = 0;        // SDL_GetTicks() time the message disappears
    // Show `msg` in the HUD for a couple of seconds.
    auto flashStatus = [&](const char* msg, bool error) {
        status = msg;
        statusError = error;
        statusUntil = SDL_GetTicks() + 2000;
    };
    // The windows as last loaded or saved: quitting asks first when they differ from it.
    std::vector<unsigned char> savedSnapshot = projectSnapshot(tilesets);
    History history;  // Ctrl+Z / Ctrl+Y
    history.reset(tilesets);
    bool historyPending = false;  // a click or key may have changed the windows since the last commit
    ContextMenu menu;
    MenuBar menuBar;
    menuBar.recent = toolSettings.recent;
    LayersPanel layers;
    DetailsPanel details;  // along the bottom: the selection, and a viewer's frames
    NewTilesetDialog dialog;
    NewTileMapDialog mapDialog;
    DeleteDialog delDialog;
    ResizeDialog resizeDialog;
    QuitDialog quitDialog;
    SDL_StopTextInput();  // SDL starts with text input on; only the dialog needs it
    SDL_Color brushColor = PALETTE[1];
    Tool tool = Tool::Brush;
    bool fillContiguous = toolSettings.fillContiguous;  // Fill, Wand: only the connected area (checkbox)
    FillScope fillScope = toolSettings.fillScope;  // Fill, Wand: what they may reach (radio buttons)
    bool moveSnap = toolSettings.moveSnap;  // Select / Move: windows move by whole tiles (checkbox)
    auto paintColor = [&] { return tool == Tool::Eraser ? ERASE_COLOR : brushColor; };
    WindowRef selection;   // CurrentSelection: the window picked with the Select tool, if any
    PixelSelection pixelSelection;  // the pixels picked with the magic wand, if any
    int pickTileset = 0;  // TileEdit: id of the tileset the picked tile is from, 0 if none picked
    int pickTile = -1;     // and the tile's index in it
    std::vector<SDL_Color> copiedTile;  // tile menu > Copy: its pixels, empty if none copied
    // Index of the only window whose canvas holds world pixel (wx, wy), -1 if none or several.
    auto soleWindowAt = [&](int wx, int wy) {
        int found = -1;
        for (int i = 0; i < (int)tilesets.size(); ++i)
            if (tilesets[i].contains(wx, wy)) {
                if (found >= 0) return -1;
                found = i;
            }
        return found;
    };
    int paintTarget = -1;          // tileset being painted, -1 if not painting
    bool emptyStroke = false;      // TileEdit: the stroke on `paintTarget` empties cells (Shift)
    // TileEdit: whether a stroke on `t` empties its cells: the current one, or one started now.
    auto emptiesCells = [&](const Tileset& t) {
        return tool == Tool::TileEdit && t.isMap() &&
               (paintTarget >= 0 ? emptyStroke : (SDL_GetModState() & KMOD_SHIFT) != 0);
    };
    // TileEdit paints only on tilemaps (cells) and animation viewers (their current frame) that
    // use the tileset the picked tile comes from; it can empty the cells of any tilemap.
    auto canPlaceOn = [&](const Tileset& t) {
        if (emptiesCells(t)) return true;
        return !t.paintable() && pickTile >= 0 && t.tilesetId == pickTileset;
    };
    // Window a Brush / Eraser / Fill / Wand / TileEdit / Offset stroke starting at world pixel (wx, wy) acts
    // on, given `hit`, the topmost window part under the mouse; -1 if none. The current layer,
    // even where other windows cover it; else the window clicked, where no other window overlaps
    // it and the tool has something to act on there (it then becomes the current layer).
    // Offset acts on tilesets only.
    auto strokeTarget = [&](int wx, int wy, Hit hit) {
        if (hit.part == Part::Title) return -1;
        int cur = findWindow(tilesets, selection);
        if (cur >= 0 && tilesets[cur].contains(wx, wy) &&
            (tool != Tool::TileEdit || canPlaceOn(tilesets[cur])) &&
            (tool != Tool::Offset || tilesets[cur].paintable()))
            return cur;
        int sole = soleWindowAt(wx, wy);
        if (sole < 0 || hit.index != sole || hit.part != Part::Body) return -1;
        const Tileset& t = tilesets[sole];
        int sx, sy;
        bool ok = tool == Tool::TileEdit ? canPlaceOn(t)
                : tool == Tool::Offset   ? t.paintable()
                : t.paintable() || t.sourcePixel(wx, wy, findTileset(tilesets, t.tilesetId), sx, sy);
        return ok ? sole : -1;
    };

    // Whether Alt + left-click picks with the current tool.
    auto canPick = [&] {
        return tool == Tool::Brush || tool == Tool::Eraser || tool == Tool::Fill || tool == Tool::TileEdit;
    };
    // Alt + left-click at screen (sx, sy), world pixel (wx, wy), over a window's content.
    // Brush / Eraser / Fill: the brush color becomes the topmost non-transparent pixel
    // shown there (through transparent pixels and empty cells). TileEdit: the picked tile becomes
    // the tile under the mouse in a tileset, or the one a tilemap cell or viewer frame shows (the
    // topmost window with a tile there, through empty cells). With `tileMenu` (a right-click), only
    // a tileset's tile is picked, with TileEdit, and the menu to change it opens. False if there
    // is nothing to pick.
    auto pickUnder = [&](int sx, int sy, int wx, int wy, bool tileMenu) {
        if (tileMenu && tool != Tool::TileEdit) return false;
        Hit hit = hitTest(tilesets, cam, sx, sy);
        if (hit.part != Part::Body) return false;
        if (tool == Tool::TileEdit) {
            // The topmost window with a tile there, through empty cells (they show what is
            // beneath them), as the color pick goes through transparent pixels.
            for (int i = (int)tilesets.size() - 1; i >= 0; --i) {
                const Tileset& t = tilesets[i];
                if (!t.contains(wx, wy)) continue;
                if (t.paintable()) {
                    pickTileset = t.id; pickTile = t.tileIndexAt(wx, wy);
                    if (tileMenu)
                        menu.showTile(sx, sy, t.id, pickTile,
                                      copiedTile.size() == (size_t)t.tile * t.tile, w, h);
                    return true;
                }
                const Tileset* src = findTileset(tilesets, t.tilesetId);
                int col, row;
                t.cellAt(wx, wy, col, row);
                int index = t.cellTile(col, row);
                if (!src || index < 0 || index >= src->tileCount()) continue;
                if (tileMenu) return false;  // the menu is only for a tileset's own tiles
                pickTileset = src->id; pickTile = index;
                return true;
            }
            return false;
        }
        if (!canPick()) return false;
        int i = pickWindow(tilesets, wx, wy);
        if (i < 0) return false;
        const Tileset& t = tilesets[i];
        if (t.paintable()) {
            brushColor = t.pixels[(size_t)(wy - t.y) * t.w + (wx - t.x)];
            return true;
        }
        const Tileset* src = findTileset(tilesets, t.tilesetId);
        int tx, ty;
        if (!t.sourcePixel(wx, wy, src, tx, ty)) return false;
        brushColor = src->pixels[(size_t)ty * src->w + tx];
        return true;
    };

    bool running = true;
    bool spaceHeld = false;
    bool spaceTap = false;         // Space is down and has not panned yet: its release toggles playback
    bool showChrome = true;        // G: show the grids and window frames
    Uint8 panButton = 0;           // mouse button currently panning, 0 if none
    bool rightDown = false;        // right button held but not (yet) panning
    int rightStartX = 0, rightStartY = 0;
    int lastPx = 0, lastPy = 0;    // last painted world pixel
    // Brush / Eraser with Shift: the stroke on `paintTarget` is a straight line from this world pixel to
    // the mouse, only previewed until the button is released.
    bool lineStroke = false;
    int lineStartX = 0, lineStartY = 0;
    // Offset tool, while dragging in tileset `paintTarget`: the tile being shifted, the world
    // pixel the drag started on, and the tile's pixels as they were then (the shift is always
    // applied to these, so dragging back restores the tile exactly).
    int offsetTile = -1;
    int offsetStartX = 0, offsetStartY = 0;
    std::vector<SDL_Color> offsetOriginal;
    int dragTarget = -1;           // tileset being moved by its title bar, -1 if none
    int dragTileX = 0, dragTileY = 0;    // its world position when the drag (re)started
    int dragMouseX = 0, dragMouseY = 0;  // mouse screen position at that moment
    // Resizing window `resizeTarget` (-1 if none) by dragging the edges `resizeEdges` of its frame:
    // the world distance from the mouse to the edges grabbed, and the size the drag proposes
    // (top-left corner in world pixels, size in tiles), applied on release.
    int resizeTarget = -1, resizeEdges = 0;
    float resizeGrabX = 0, resizeGrabY = 0;
    int resizeX = 0, resizeY = 0, resizeCols = 0, resizeRows = 0;
    float wheelAccum = 0;          // collects fractional (touchpad) scrolling until a full step
    Uint64 last = SDL_GetPerformanceCounter();

    // World coordinate `v` moved down to a multiple of `tile`: a new window's corner goes on the
    // corner of the tile-sized cell under the click, so its cells line up with others like it.
    auto snapToTile = [](int v, int tile) {
        if (tile <= 0) return v;
        return (int)(std::floor(v / (float)tile) * tile);
    };

    // Delete window `index` (a tileset with every window that uses it) and forget what pointed
    // at the deleted windows.
    auto removeWindow = [&](int index) {
        deleteWindow(tilesets, index);
        if (findWindow(tilesets, selection) < 0) selection = WindowRef{};
        if (!findTileset(tilesets, pickTileset)) { pickTileset = 0; pickTile = -1; }
        paintTarget = -1;  // indices shifted: end any stroke or drag
        dragTarget = -1;
        resizeTarget = -1;
        layers.cancelPress();
        layers.scrollBy(0, h, (int)tilesets.size());  // keep the list in range
    };

    // Delete the current selection, if any; a tileset or tilemap asks first.
    auto deleteSelection = [&] {
        int i = findWindow(tilesets, selection);
        if (i < 0) return;
        if (tilesets[i].paintable() || tilesets[i].isMap()) delDialog.show(tilesets, i);
        else                                                removeWindow(i);
    };

    // Copy the current selection, if any, to the free space on its right, one layer above it,
    // and select the copy.
    auto duplicateSelection = [&] {
        const int i = findWindow(tilesets, selection);
        if (i < 0 || paintTarget >= 0 || dragTarget >= 0 || resizeTarget >= 0 || layers.pressed >= 0)
            return;  // indices are about to shift: not during a stroke or drag
        Tileset copy = tilesets[i];
        copy.tex = nullptr;
        if (copy.paintable() && !createTexture(renderer, copy)) {
            flashStatus("DUPLICATE FAILED", true);
            return;
        }
        copy.id = copy.paintable() ? nextTilesetId++ : copy.isMap() ? nextTileMapId++ : nextViewerId++;
        std::string base = copy.name;  // cut so the new name fits in its row
        while (!base.empty() && textWidth((base + " copy").c_str()) > LayersPanel::NAME_W) base.pop_back();
        copy.name = base + " copy";
        // Move right by whole tiles, so the grids still line up, leaving room for the frames.
        const int gap = (16 + copy.tile - 1) / copy.tile * copy.tile;
        auto overlaps = [&] {
            for (const Tileset& t : tilesets)
                if (copy.x < t.x + t.w && t.x < copy.x + copy.w &&
                    copy.y < t.y + t.h && t.y < copy.y + copy.h) return true;
            return false;
        };
        do copy.x += copy.w + gap; while (overlaps());
        selection = WindowRef{copy.kind, copy.id};
        tilesets.insert(tilesets.begin() + i + 1, std::move(copy));
    };

    // End any stroke, drag or pan: a dialog is about to take the button release.
    auto endDrags = [&] {
        paintTarget = -1;
        dragTarget = -1;
        resizeTarget = -1;
        panButton = 0;
        rightDown = false;
        layers.cancelPress();
    };

    // `path` is now the project's file, and first of the recent ones.
    auto setProjectFile = [&](const std::string& path) {
        projectFile = path;
        const std::vector<std::string> before = toolSettings.recent;
        toolSettings.addRecent(path);
        menuBar.recent = toolSettings.recent;
        if (toolSettings.recent != before) saveToolSettings(toolSettings);
    };

    // Keep the export folder in the settings, for the project's file if it has one yet.
    auto rememberExportFolder = [&] {
        if (projectFile.empty() || toolSettings.exportFolder(projectFile) == exportFolder) return;
        toolSettings.setExportFolder(projectFile, exportFolder);
        saveToolSettings(toolSettings);
    };

    // Write the project to `path`, which becomes its file, and say how it went in the HUD.
    auto saveTo = [&](const std::string& path) {
        SavedView view{cam.toWorldX(w / 2.0f), cam.toWorldY(h / 2.0f), cam.zoom};
        bool ok = saveProject(path, tilesets, view);
        if (ok) {
            savedSnapshot = projectSnapshot(tilesets);
            setProjectFile(path);
            rememberExportFolder();  // chosen before the project had this file
        }
        flashStatus(ok ? "SAVED" : "SAVE FAILED", !ok);
        return ok;
    };
    // Save As: ask for the file first. False if canceled or failed.
    auto saveAs = [&] {
        endDrags();
        bool failed = false;
        std::string path = askSavePath(window, projectFile, failed);
        if (failed) flashStatus("SAVE FAILED", true);
        return !path.empty() && saveTo(path);
    };
    // Save, also from the unsaved changes dialog. A new project has no file yet: ask for one.
    auto saveNow = [&] { return projectFile.empty() ? saveAs() : saveTo(projectFile); };

    // Export every tileset as a PNG to the project's export folder. Asks for the folder if there
    // is none yet, if it is gone, or with `ask`.
    auto exportNow = [&](bool ask) {
        endDrags();
        if (std::none_of(tilesets.begin(), tilesets.end(), [](const Tileset& t) { return t.paintable(); })) {
            flashStatus("NO TILESETS TO EXPORT", true);
            return;
        }
        std::string folder = exportFolder;
        std::error_code ec;
        if (ask || folder.empty() || !std::filesystem::is_directory(std::filesystem::u8path(folder), ec)) {
            bool failed = false;
            const std::string start = !folder.empty() ? folder
                : std::filesystem::u8path(projectFile).parent_path().u8string();
            folder = askExportFolder(window, start, failed);
            if (failed) flashStatus("EXPORT FAILED", true);
            if (folder.empty()) return;
            // A newly chosen folder may hold someone else's files with these names.
            const int existing = folder == exportFolder ? 0 : countExisting(folder, tilesets);
            if (existing > 0) {
                const SDL_MessageBoxButtonData buttons[] = {
                    {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
                    {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Replace"}};
                const std::string text = std::to_string(existing) +
                    (existing == 1 ? " file" : " files") + " in this folder will be replaced:\n" + folder;
                const SDL_MessageBoxData box{SDL_MESSAGEBOX_WARNING, window, "Export Tilesets",
                                             text.c_str(), 2, buttons, nullptr};
                int button = 0;
                if (SDL_ShowMessageBox(&box, &button) != 0) flashStatus("EXPORT FAILED", true);
                if (button != 1) return;
            }
        }
        const bool ok = exportTilesets(folder, tilesets);
        if (ok) {
            exportFolder = folder;
            rememberExportFolder();
        }
        flashStatus(ok ? "EXPORTED" : "EXPORT FAILED", !ok);
    };

    // Put another project's windows in place of the current ones, saved and with nothing to undo.
    auto replaceWindows = [&](std::vector<Tileset> windows) {
        endDrags();
        menu.open = false;  // it may be about a tile of the old project
        for (Tileset& t : tilesets) SDL_DestroyTexture(t.tex);
        tilesets = std::move(windows);
        selection = WindowRef{};
        pixelSelection.clear();
        pickTileset = 0; pickTile = -1;
        layers.scroll = 0;
        savedSnapshot = projectSnapshot(tilesets);
        history.reset(tilesets);
        historyPending = false;
    };
    // Start an empty project, without a file.
    auto newProject = [&] {
        replaceWindows({});
        nextTilesetId = nextTileMapId = nextViewerId = 1;
        projectFile.clear();
        exportFolder.clear();
        cam.reset(w, h);
    };
    std::string openTarget;  // the recent project to open, empty to ask for a file
    // Open `openTarget`, or ask for a project file and open it. If canceled or unreadable, the
    // current project stays.
    auto openProject = [&] {
        endDrags();
        bool failed = false;
        std::string path = openTarget;
        if (path.empty()) path = askOpenPath(window, projectFile, failed);
        if (path.empty()) {
            if (failed) flashStatus("OPEN FAILED", true);
            return;
        }
        std::vector<Tileset> windows;
        if (!loadProject(renderer, path, windows, savedView, nextTilesetId, nextTileMapId,
                         nextViewerId)) {
            flashStatus("OPEN FAILED", true);
            return;
        }
        replaceWindows(std::move(windows));
        setProjectFile(path);
        exportFolder = toolSettings.exportFolder(path);
        applyView();
        flashStatus("OPENED", false);
    };

    // Quit (File > Quit or closing the window), start a new project or open another: at once if
    // everything is saved, else ask first.
    using Leave = QuitDialog::Reason;
    auto leaveProject = [&](Leave why) {
        switch (why) {
        case Leave::Quit: running = false; break;
        case Leave::New:  newProject(); break;
        case Leave::Open: openProject(); break;
        }
    };
    auto requestLeave = [&](Leave why) {
        if (layers.renaming) layers.endRename(tilesets, true);  // keep a name being typed
        if (details.editing) details.endEdit(tilesets, true);  // and a tile index
        menuBar.close();
        if (projectSnapshot(tilesets) == savedSnapshot) {
            leaveProject(why);
            return;
        }
        dialog.close(); mapDialog.close(); delDialog.close();  // one dialog at a time
        resizeDialog.close();
        menu.open = false;
        endDrags();
        quitDialog.show(why);
    };

    // Open a project: `path`, a recent one, or empty to ask for a file.
    auto requestOpen = [&](const std::string& path) {
        std::error_code ec;
        if (!path.empty() && !std::filesystem::exists(std::filesystem::u8path(path), ec)) {
            toolSettings.removeRecent(path);
            menuBar.recent = toolSettings.recent;
            saveToolSettings(toolSettings);
            flashStatus("FILE NOT FOUND", true);
            return;
        }
        openTarget = path;
        requestLeave(Leave::Open);
    };

    // A click on the details panel's viewer button `b`: play from the current frame, stop on it,
    // step to the previous / next frame (wrapping around), or add an empty frame after the
    // current one and show it. Stepping or adding stops playback, to show the frame chosen.
    auto viewerButton = [&](Tileset& v, int b) {
        const int n = (int)v.frames.size();
        if (b == DetailsPanel::PLAY) {
            if (!v.playing) { v.playing = true; v.playClock = 0; }
            return;
        }
        v.playing = false;
        if (b == DetailsPanel::PREV) v.frame = (v.frame + n - 1) % n;
        else if (b == DetailsPanel::NEXT) v.frame = (v.frame + 1) % n;
        else if (b == DetailsPanel::ADD && n < MAX_FRAMES) {
            v.frames.insert(v.frames.begin() + v.frame + 1, Tileset::EMPTY_TILE);
            ++v.frame;
        }
    };

    // A tap of Space: stop every viewer if any is playing, else play them all from their
    // current frame.
    auto toggleAllViewers = [&]() {
        bool any = false;
        for (const Tileset& t : tilesets) any = any || (t.isViewer() && t.playing);
        for (Tileset& t : tilesets)
            if (t.isViewer()) {
                if (!any && !t.playing) t.playClock = 0;
                t.playing = !any;
            }
    };

    // Ctrl+Z / Ctrl+Y: step back or forward through the history, between strokes and drags.
    auto stepHistory = [&](bool redo) {
        if (paintTarget >= 0 || dragTarget >= 0 || resizeTarget >= 0 || layers.pressed >= 0) return;
        history.commit(tilesets);  // a change not recorded yet is the one to undo
        historyPending = false;
        if (!(redo ? history.canRedo() : history.canUndo())) return;
        if (!(redo ? history.redo(renderer, tilesets) : history.undo(renderer, tilesets))) {
            flashStatus(redo ? "REDO FAILED" : "UNDO FAILED", true);
            return;
        }
        menu.open = false;
        if (findWindow(tilesets, selection) < 0) selection = WindowRef{};
        const Tileset* picked = findTileset(tilesets, pickTileset);
        if (!picked || pickTile >= picked->tileCount()) { pickTileset = 0; pickTile = -1; }
        layers.scrollBy(0, h, (int)tilesets.size());  // keep the list in range
        // New windows take the next free id, so redone windows keep theirs.
        nextTilesetId = nextTileMapId = nextViewerId = 1;
        for (const Tileset& t : tilesets) {
            int& next = t.paintable() ? nextTilesetId : t.isMap() ? nextTileMapId : nextViewerId;
            next = SDL_max(next, t.id + 1);
        }
    };

    // Run an item of the menu bar; `recent`: the project's index, for OpenRecent.
    auto runMenuAction = [&](MenuAction action, int recent) {
        switch (action) {
        case MenuAction::New:    requestLeave(Leave::New); break;
        case MenuAction::Open:   requestOpen({}); break;
        case MenuAction::OpenRecent:  // a copy: the list changes
            requestOpen(std::string(menuBar.recent[recent]));
            break;
        case MenuAction::Save:   saveNow(); break;
        case MenuAction::SaveAs: saveAs(); break;
        case MenuAction::Export:   exportNow(false); break;
        case MenuAction::ExportTo: exportNow(true); break;
        case MenuAction::Quit:   requestLeave(Leave::Quit); break;
        case MenuAction::Undo:   stepHistory(false); break;
        case MenuAction::Redo:   stepHistory(true); break;
        case MenuAction::None:   break;
        }
    };

    // Run an item of the right-click menu.
    auto runContextAction = [&](ContextMenu::Action action) {
        using Action = ContextMenu::Action;
        Tileset* t = findTileset(tilesets, menu.tilesetId);  // for the tile actions
        switch (action) {
        // The dialogs keep the clicked world point; the new window's corner is snapped to its
        // tile size once that is known (see snapToTile).
        case Action::AddTileset: dialog.show(menu.wx, menu.wy); break;  // asks for the size
        case Action::AddTileMap: mapDialog.show(menu.wx, menu.wy, tilesets, false); break;  // and the tileset
        case Action::AddViewer:  mapDialog.show(menu.wx, menu.wy, tilesets, true); break;
        case Action::CopyTile:   if (t) copiedTile = t->tilePixels(menu.tile); break;
        case Action::PasteTile:  if (t) t->setTilePixels(menu.tile, copiedTile); break;
        case Action::RotateTile: if (t) t->rotateTile(menu.tile); break;
        case Action::MirrorTile: if (t) t->mirrorTile(menu.tile); break;
        case Action::DuplicateLayer: duplicateSelection(); break;
        case Action::DeleteLayer:    deleteSelection(); break;
        case Action::None:       break;
        }
    };

    // Switching tools ends the current stroke, so it never continues with another tool.
    auto setTool = [&](Tool t) { tool = t; paintTarget = -1; };

    // World pixel under a screen point.
    auto worldPixel = [&](int sx, int sy, int& px, int& py) {
        px = (int)std::floor(cam.toWorldX((float)sx));
        py = (int)std::floor(cam.toWorldY((float)sy));
    };

    // Brush / Eraser stroke segment on window `t`: a tileset's own pixels, or for a tilemap the
    // pixels of its tileset's tiles shown under the stroke.
    auto paintPixels = [&](Tileset& t, int x0, int y0, int x1, int y1) {
        if (t.paintable()) {
            t.line(x0, y0, x1, y1, paintColor());
        } else if (Tileset* src = findTileset(tilesets, t.tilesetId)) {
            t.lineThrough(*src, x0, y0, x1, y1, paintColor());
        }
    };

    // Start (or restart, after a zoom) a title-bar drag from the current mouse position.
    auto anchorDrag = [&](int sx, int sy) {
        dragTileX = tilesets[dragTarget].x;
        dragTileY = tilesets[dragTarget].y;
        dragMouseX = sx; dragMouseY = sy;
    };

    // Start resizing window `index` by its `edges`, grabbed at screen point (sx, sy).
    auto beginResize = [&](int index, int edges, int sx, int sy) {
        const Tileset& t = tilesets[index];
        resizeTarget = index;
        resizeEdges = edges;
        resizeX = t.x; resizeY = t.y; resizeCols = t.cols(); resizeRows = t.rows();
        float edgeX = (edges & EDGE_LEFT) ? (float)t.x : (float)(t.x + t.w);
        resizeGrabX = edgeX - cam.toWorldX((float)sx);
        float edgeY = (edges & EDGE_TOP) ? (float)t.y : (float)(t.y + t.h);
        resizeGrabY = edgeY - cam.toWorldY((float)sy);
    };
    // Follow the mouse at screen point (sx, sy): the edges grabbed go to the nearest tile
    // boundary, keeping the window 1 tile to its maximum size per side.
    auto updateResize = [&](int sx, int sy) {
        const Tileset& t = tilesets[resizeTarget];
        int maxTiles = t.paintable() ? SDL_min(MAX_TILES, MAX_TILESET_PX / t.tile) : MAX_TILES;
        float ex = cam.toWorldX((float)sx) + resizeGrabX;  // where the edges grabbed would go
        float ey = cam.toWorldY((float)sy) + resizeGrabY;
        // Tiles from the window's top-left corner to the edge, rounded to the nearest.
        auto tilesTo = [&](float e, int origin) { return (int)std::lround((e - origin) / t.tile); };
        if (resizeEdges & EDGE_RIGHT) {
            resizeCols = SDL_clamp(tilesTo(ex, t.x), 1, maxTiles);
            resizeX = t.x;
        } else if (resizeEdges & EDGE_LEFT) {  // the right edge stays where it is
            resizeCols = SDL_clamp(t.cols() - tilesTo(ex, t.x), 1, maxTiles);
            resizeX = t.x + t.w - resizeCols * t.tile;
        }
        if (resizeEdges & EDGE_BOTTOM) {
            resizeRows = SDL_clamp(tilesTo(ey, t.y), 1, maxTiles);
            resizeY = t.y;
        } else if (resizeEdges & EDGE_TOP) {  // the bottom edge stays where it is
            resizeRows = SDL_clamp(t.rows() - tilesTo(ey, t.y), 1, maxTiles);
            resizeY = t.y + t.h - resizeRows * t.tile;
        }
    };
    // Resize window `index`; a tileset's picked tile follows its tile.
    auto applyResize = [&](int index, int x, int y, int cols, int rows) {
        Tileset& t = tilesets[index];
        const int oldCols = t.cols(), oldRows = t.rows();
        const int dCol = (x - t.x) / t.tile, dRow = (y - t.y) / t.tile;
        const bool picked = t.paintable() && t.id == pickTileset;
        if (!resizeWindow(renderer, tilesets, index, x, y, cols, rows)) {
            flashStatus("RESIZE FAILED", true);
            return;
        }
        if (picked) {
            pickTile = remapTileIndex(pickTile, oldCols, oldRows, dCol, dRow, cols, rows);
            if (pickTile < 0) pickTileset = 0;
        }
    };
    // Releasing the drag: resize at once, or ask first if content would be lost.
    auto finishResize = [&] {
        const int i = resizeTarget;
        resizeTarget = -1;
        const Tileset& t = tilesets[i];
        if (resizeX == t.x && resizeY == t.y && resizeCols == t.cols() && resizeRows == t.rows())
            return;  // unchanged
        ResizeLoss loss = resizeLoss(tilesets, i, resizeX, resizeY, resizeCols, resizeRows);
        if (loss.any()) {
            menu.open = false;
            resizeDialog.show(t, resizeX, resizeY, resizeCols, resizeRows, loss.tiles, loss.cells);
        } else {
            applyResize(i, resizeX, resizeY, resizeCols, resizeRows);
        }
    };

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            // Changes come from clicks and keys (a stroke or drag ends with a button release).
            if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_KEYDOWN)
                historyPending = true;
            if (quitDialog.open) {  // modal too, same rules as the dialogs below
                using Action = QuitDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:  // a held key, still repeating, must not answer
                    if (!e.key.repeat) act = quitDialog.onKey(e.key.keysym.sym);
                    break;
                case SDL_TEXTINPUT:   break;
                case SDL_MOUSEMOTION: quitDialog.hover = quitDialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:  break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = quitDialog.onClick(e.button.x, e.button.y, w, h);
                    break;
                case SDL_QUIT: break;  // closing the window again: the dialog is the answer
                default: consumed = false; break;
                }
                if (act == Action::Save || act == Action::Discard) {
                    quitDialog.close();
                    // A failed (shown in the HUD) or canceled save goes back to editing.
                    if (act == Action::Discard || saveNow()) leaveProject(quitDialog.reason);
                } else if (act == Action::Cancel) {
                    quitDialog.close();
                }
                if (consumed) continue;
            }

            if (dialog.open) {
                // The dialog is modal: it takes keyboard and mouse input. Quit, window events and
                // key/button releases still go through below so no key or button stays "held".
                using Action = NewTilesetDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:     act = dialog.onKey(e.key.keysym.sym, e.key.keysym.mod); break;
                case SDL_TEXTINPUT:   dialog.onText(e.text.text); break;
                case SDL_MOUSEMOTION: dialog.hover = dialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:  break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = dialog.onClick(e.button.x, e.button.y, w, h);
                    break;
                default: consumed = false; break;
                }
                if (act == Action::Create) {
                    int tile = dialog.value(0);
                    if (createTileset(renderer, tilesets, nextTilesetId, snapToTile(dialog.wx, tile),
                                      snapToTile(dialog.wy, tile), tile, dialog.value(1), dialog.value(2)))
                        ++nextTilesetId;
                    dialog.close();
                } else if (act == Action::Cancel) {
                    dialog.close();
                }
                if (consumed) continue;
            }

            if (mapDialog.open) {  // modal too, same rules as above
                using Action = NewTileMapDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:     act = mapDialog.onKey(e.key.keysym.sym, e.key.keysym.mod); break;
                case SDL_TEXTINPUT:   mapDialog.onText(e.text.text); break;
                case SDL_MOUSEMOTION: mapDialog.hover = mapDialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:
                    mapDialog.scrollBy(e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? e.wheel.y : -e.wheel.y);
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = mapDialog.onClick(e.button.x, e.button.y, w, h, e.button.clicks);
                    break;
                default: consumed = false; break;
                }
                if (act == Action::Create) {
                    const NewTileMapDialog::Entry& ts = mapDialog.chosen();
                    int x = snapToTile(mapDialog.wx, ts.tile), y = snapToTile(mapDialog.wy, ts.tile);
                    if (mapDialog.viewer)
                        createAnimationViewer(tilesets, nextViewerId++, x, y, ts.id, ts.tile);
                    else
                        createTileMap(tilesets, nextTileMapId++, x, y, ts.id,
                                      ts.tile, mapDialog.value(0), mapDialog.value(1));
                    mapDialog.close();
                } else if (act == Action::Cancel) {
                    mapDialog.close();
                }
                if (consumed) continue;
            }

            if (delDialog.open) {  // modal too, same rules as above
                using Action = DeleteDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:  // a held Enter, still repeating, must not confirm
                    if (!e.key.repeat) act = delDialog.onKey(e.key.keysym.sym);
                    break;
                case SDL_TEXTINPUT:   break;
                case SDL_MOUSEMOTION: delDialog.hover = delDialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:  break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = delDialog.onClick(e.button.x, e.button.y, w, h);
                    break;
                default: consumed = false; break;
                }
                if (act == Action::Delete) {
                    Tileset::Kind kind = delDialog.map ? Tileset::Kind::TileMap : Tileset::Kind::Tileset;
                    int i = findWindow(tilesets, WindowRef{kind, delDialog.id});
                    if (i >= 0) removeWindow(i);
                    delDialog.close();
                } else if (act == Action::Cancel) {
                    delDialog.close();
                }
                if (consumed) continue;
            }

            if (resizeDialog.open) {  // modal too, same rules as above
                using Action = ResizeDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:  // a held Enter, still repeating, must not confirm
                    if (!e.key.repeat) act = resizeDialog.onKey(e.key.keysym.sym);
                    break;
                case SDL_TEXTINPUT:   break;
                case SDL_MOUSEMOTION: resizeDialog.hover = resizeDialog.buttonAt(e.motion.x, e.motion.y, w, h); break;
                case SDL_MOUSEWHEEL:  break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT)
                        act = resizeDialog.onClick(e.button.x, e.button.y, w, h);
                    break;
                default: consumed = false; break;
                }
                if (act == Action::Resize) {
                    Tileset::Kind kind = resizeDialog.map ? Tileset::Kind::TileMap : Tileset::Kind::Tileset;
                    int i = findWindow(tilesets, WindowRef{kind, resizeDialog.id});
                    if (i >= 0)
                        applyResize(i, resizeDialog.x, resizeDialog.y, resizeDialog.cols, resizeDialog.rows);
                    resizeDialog.close();
                } else if (act == Action::Cancel) {
                    resizeDialog.close();
                }
                if (consumed) continue;
            }

            if (details.editing) {
                // Typing a frame's tile index in the details panel takes the keyboard, like
                // renaming below (Enter: save, Esc: cancel, Tab / Shift+Tab: save and edit the
                // next / previous frame, Up / Down: +-1). A click anywhere saves, then goes on.
                bool consumed = true;
                switch (e.type) {
                case SDL_TEXTINPUT: details.onText(e.text.text); break;
                case SDL_KEYDOWN:
                    switch (e.key.keysym.sym) {
                    case SDLK_RETURN: case SDLK_KP_ENTER: details.endEdit(tilesets, true); break;
                    case SDLK_ESCAPE:    details.endEdit(tilesets, false); break;
                    case SDLK_BACKSPACE: details.onBackspace(); break;
                    case SDLK_TAB:
                        details.editNext(tilesets, (e.key.keysym.mod & KMOD_SHIFT) ? -1 : 1);
                        break;
                    case SDLK_UP:   details.stepValue(tilesets, +1); break;
                    case SDLK_DOWN: details.stepValue(tilesets, -1); break;
                    default: break;
                    }
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    details.endEdit(tilesets, true);
                    consumed = false;
                    break;
                default: consumed = false; break;
                }
                if (consumed) continue;
            }

            if (layers.renaming) {
                // Renaming a layer takes the keyboard (Enter: save, Esc: cancel). A click
                // anywhere saves, then goes on as usual. Key releases still go through below.
                bool consumed = true;
                switch (e.type) {
                case SDL_TEXTINPUT: layers.onText(e.text.text); break;
                case SDL_KEYDOWN:
                    switch (e.key.keysym.sym) {
                    case SDLK_RETURN: case SDLK_KP_ENTER: layers.endRename(tilesets, true); break;
                    case SDLK_ESCAPE:    layers.endRename(tilesets, false); break;
                    case SDLK_BACKSPACE: layers.onBackspace(); break;
                    default: break;
                    }
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    layers.endRename(tilesets, true);
                    consumed = false;
                    break;
                default: consumed = false; break;
                }
                if (consumed) continue;
            }

            switch (e.type) {
            case SDL_QUIT:
                requestLeave(Leave::Quit);
                break;

            case SDL_WINDOWEVENT:
                // Keep the view centered on the same spot when the window resizes.
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    int nw, nh;
                    SDL_GetRendererOutputSize(renderer, &nw, &nh);
                    cam.x += (w - nw) / 2.0f / cam.zoom;
                    cam.y += (h - nh) / 2.0f / cam.zoom;
                    w = nw; h = nh;
                    menu.open = false;
                }
                break;

            case SDL_MOUSEBUTTONDOWN: {
                const int mx = e.button.x, my = e.button.y;
                if (menuBar.isOpen() || MenuBar::contains(my)) {
                    // The menu bar takes every click over it and, while a menu is open, anywhere:
                    // a title opens or closes its menu, an item runs on release (see below), and
                    // the rest dismisses the menu.
                    if (panButton) break;
                    menu.open = false;
                    if (menuBar.itemAt(mx, my) >= 0) break;
                    int title = e.button.button == SDL_BUTTON_LEFT ? MenuBar::titleAt(mx, my) : -1;
                    menuBar.open = title == menuBar.open ? -1 : title;
                    break;
                }
                if (menu.open) {
                    // Any click while the menu is open is consumed: run the item or dismiss.
                    if (e.button.button == SDL_BUTTON_LEFT) {
                        int item = menu.itemAt(mx, my);
                        if (menu.palette) {  // the overlay color of the current selection
                            const int i = findWindow(tilesets, selection);
                            if (item >= 0 && i >= 0) tilesets[i].overlay = PALETTE[item];
                            menu.open = false;
                            break;
                        }
                        if (item >= 0 && !menu.items[item].enabled) break;  // dimmed: stays open
                        menu.open = false;
                        if (item >= 0) runContextAction(menu.items[item].action);
                        break;
                    }
                    menu.open = false;  // other buttons dismiss and carry on as usual
                }
                if (panButton) break;

                if (Toolbox::contains(mx)) {  // the toolbox takes every click over it
                    int b = Toolbox::buttonAt(mx, my);
                    int c = Toolbox::swatchAt(mx, my);
                    if (e.button.button == SDL_BUTTON_LEFT && b >= 0) setTool(Toolbox::TOOLS[b]);
                    if (e.button.button == SDL_BUTTON_LEFT && c >= 0) brushColor = PALETTE[c];
                    break;
                }
                if (PropertyBar::contains(mx, my, w)) {  // so does the property bar
                    int item = PropertyBar::itemAt(tool, mx, my);
                    if (e.button.button != SDL_BUTTON_LEFT || item < 0) break;
                    if (item == PropertyBar::ITEM_SNAP) {
                        moveSnap = !moveSnap;
                    } else if (item == PropertyBar::ITEM_CONTIGUOUS) {
                        if (fillScope != FillScope::All) fillContiguous = !fillContiguous;
                    } else {
                        fillScope = (FillScope)(item - PropertyBar::ITEM_SCOPE);
                    }
                    toolSettings.fillContiguous = fillContiguous;
                    toolSettings.fillScope = fillScope;
                    toolSettings.moveSnap = moveSnap;
                    saveToolSettings(toolSettings);
                    break;
                }
                if (LayersPanel::contains(mx, w)) {  // so does the layers panel
                    if (LayersPanel::overDelete(mx, my, w)) {
                        if (e.button.button == SDL_BUTTON_LEFT) deleteSelection();
                        break;
                    }
                    int i = layers.layerAt(mx, my, w, h, (int)tilesets.size());
                    if (e.button.button == SDL_BUTTON_LEFT && i >= 0) {
                        selection = WindowRef{tilesets[i].kind, tilesets[i].id};
                        if (LayersPanel::overOverlay(mx, w)) {  // choose its overlay color
                            menu.showOverlay(mx, my, tilesets[i].overlay, w, h);
                            break;
                        }
                        layers.press(i, my);  // dragging the row then reorders the layers
                    } else if (e.button.button == SDL_BUTTON_RIGHT && i >= 0 && paintTarget < 0 &&
                               dragTarget < 0 && resizeTarget < 0 && layers.pressed < 0) {
                        selection = WindowRef{tilesets[i].kind, tilesets[i].id};
                        menu.showLayer(mx, my, w, h);
                    }
                    break;
                }
                if (DetailsPanel::contains(mx, my, w, h)) {  // and the details panel
                    int i = findWindow(tilesets, selection);
                    if (e.button.button != SDL_BUTTON_LEFT || i < 0 || !tilesets[i].isViewer()) break;
                    Tileset& v = tilesets[i];
                    int b = DetailsPanel::buttonAt(mx, my, w, h);
                    bool onLabel = false;
                    int f = details.frameAt(mx, my, w, h, (int)v.frames.size(), onLabel);
                    if (b >= 0) {
                        viewerButton(v, b);
                    } else if (f >= 0) {  // show that frame; its index or a double-click edits it
                        v.playing = false;
                        v.frame = f;
                        if (onLabel || e.button.clicks >= 2) details.beginEdit(tilesets, i, f);
                    }
                    break;
                }

                if (e.button.button == SDL_BUTTON_MIDDLE ||
                    (e.button.button == SDL_BUTTON_LEFT && spaceHeld)) {
                    panButton = e.button.button;
                    if (spaceHeld) spaceTap = false;  // Space is used to pan, not to play
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    rightDown = true;  // becomes a pan once it moves, otherwise opens the menu
                    rightStartX = mx; rightStartY = my;
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    Hit hit = hitTest(tilesets, cam, mx, my);
                    if ((SDL_GetModState() & KMOD_ALT) && canPick() && hit.part == Part::Body) {
                        int px, py;  // pick the color or tile there, and paint nothing
                        worldPixel(mx, my, px, py);
                        pickUnder(mx, my, px, py, false);
                        break;
                    }
                    // A click on a window's frame (title bar or border) selects it, with any
                    // tool, without changing the layer order; the title bar drags it.
                    const bool onFrame = hit.part == Part::Title || hit.part == Part::Border;
                    if (onFrame)
                        selection = WindowRef{tilesets[hit.index].kind, tilesets[hit.index].id};
                    if (hit.edges) {  // its border: resize it, with any tool
                        beginResize(hit.index, hit.edges, mx, my);
                        break;
                    }
                    if (tool == Tool::Move) {
                        // Select by the frame, else by content pixels, through transparent ones,
                        // and drag what was selected to move it. Leaves the window order alone,
                        // so a window underneath can be selected and moved without raising it.
                        int i = hit.index;
                        if (!onFrame) {
                            int px, py;
                            worldPixel(mx, my, px, py);
                            i = pickWindow(tilesets, px, py);
                            selection = i >= 0 ? WindowRef{tilesets[i].kind, tilesets[i].id} : WindowRef{};
                        }
                        if (i >= 0) {
                            dragTarget = i;
                            anchorDrag(mx, my);
                        }
                        break;
                    }
                    if (tool == Tool::Brush || tool == Tool::Eraser || tool == Tool::TileEdit ||
                        tool == Tool::Offset || tool == Tool::Fill || tool == Tool::Wand) {
                        // Start a stroke on the current layer, or on a window it is allowed to
                        // switch to; the window stays where it is in the window order.
                        int px, py;
                        worldPixel(mx, my, px, py);
                        int target = strokeTarget(px, py, hit);
                        if (target >= 0 && tool == Tool::Fill) {  // a single click, no stroke
                            Tileset& t = tilesets[target];
                            selection = WindowRef{t.kind, t.id};
                            Tileset* src = t.paintable() ? nullptr : findTileset(tilesets, t.tilesetId);
                            const bool oneTile = fillScope == FillScope::Tile;
                            SDL_Color from;
                            if (fillScope == FillScope::All) {
                                if (t.colorAt(px, py, src, from))
                                    replaceColor(tilesets, from, brushColor);
                            } else if (t.paintable()) {
                                t.fill(px, py, brushColor, fillContiguous, oneTile);
                            } else if (src) {
                                t.fillThrough(*src, px, py, brushColor, fillContiguous, oneTile);
                            }
                            break;
                        }
                        if (tool == Tool::Wand) {  // a single click too
                            // Where the wand is blocked (windows overlap), the selection stays.
                            if (target >= 0 || hit.index < 0) pixelSelection.clear();
                            if (target < 0) break;
                            const Tileset& t = tilesets[target];
                            selection = WindowRef{t.kind, t.id};
                            const Tileset* src = t.paintable() ? &t : findTileset(tilesets, t.tilesetId);
                            SDL_Color from;
                            if (!src) break;
                            if (fillScope != FillScope::All) {
                                pixelSelection.add(*src, t.similarPixels(*src, px, py, fillContiguous,
                                                                         fillScope == FillScope::Tile));
                            } else if (t.colorAt(px, py, src, from)) {
                                for (const Tileset& s : tilesets)
                                    if (s.paintable()) pixelSelection.add(s, pixelsColored(s, from));
                            }
                            break;
                        }
                        if (target >= 0) {
                            Tileset& t = tilesets[target];
                            selection = WindowRef{t.kind, t.id};
                            emptyStroke = emptiesCells(t);  // before the stroke starts
                            paintTarget = target;
                            lineStroke = (tool == Tool::Brush || tool == Tool::Eraser) &&
                                         (SDL_GetModState() & KMOD_SHIFT);
                            if (tool == Tool::Offset) {  // remember the tile as it is now
                                offsetTile = t.tileIndexAt(px, py);
                                offsetOriginal = t.tilePixels(offsetTile);
                                offsetStartX = px; offsetStartY = py;
                            }
                            else if (lineStroke) { lineStartX = px; lineStartY = py; }
                            else if (tool == Tool::TileEdit)
                                t.lineCells(px, py, px, py, emptyStroke ? Tileset::EMPTY_TILE : pickTile);
                            else                             paintPixels(t, px, py, px, py);
                            lastPx = px; lastPy = py;
                            break;
                        }
                    }
                    if (hit.index < 0) break;
                    if (hit.part == Part::Body) {
                        Tileset& t = tilesets[hit.index];
                        int px, py;
                        worldPixel(mx, my, px, py);
                        if (tool == Tool::TileEdit && t.paintable()) {  // pick the tile under the mouse
                            int index = t.tileIndexAt(px, py);
                            if (index >= 0) { pickTileset = t.id; pickTile = index; }
                        }
                    }
                }
                break;
            }

            case SDL_MOUSEBUTTONUP:
                if (e.button.button == panButton) {
                    panButton = 0;
                    rightDown = false;
                } else if (e.button.button == SDL_BUTTON_RIGHT && rightDown) {
                    rightDown = false;
                    int px, py;
                    worldPixel(e.button.x, e.button.y, px, py);
                    // The add menu only on the empty background; with TileEdit, the tile
                    // menu on a tileset's tile.
                    if (hitTest(tilesets, cam, e.button.x, e.button.y).index < 0)
                        menu.showCanvas(e.button.x, e.button.y, px, py, w, h);
                    else
                        pickUnder(e.button.x, e.button.y, px, py, true);
                } else if (e.button.button == SDL_BUTTON_LEFT && menuBar.isOpen()) {
                    MenuAction action = menuBar.actionAt(e.button.x, e.button.y);
                    if ((action == MenuAction::Undo && !history.canUndo()) ||
                        (action == MenuAction::Redo && !history.canRedo()))
                        break;  // dimmed: the menu stays open
                    if (action != MenuAction::None) {
                        const int recent = menuBar.recentAt(e.button.x, e.button.y);
                        menuBar.close();
                        runMenuAction(action, recent);
                    }
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    if (resizeTarget >= 0) finishResize();
                    if (paintTarget >= 0 && lineStroke) {  // paint the line previewed
                        int px, py;
                        worldPixel(e.button.x, e.button.y, px, py);
                        paintPixels(tilesets[paintTarget], lineStartX, lineStartY, px, py);
                    }
                    paintTarget = -1;
                    dragTarget = -1;
                    layers.release(tilesets, e.button.y);
                }
                break;

            case SDL_MOUSEMOTION:
                if (rightDown && !panButton && paintTarget < 0 && dragTarget < 0 && resizeTarget < 0 &&
                    (std::abs(e.motion.x - rightStartX) > DRAG_THRESHOLD ||
                     std::abs(e.motion.y - rightStartY) > DRAG_THRESHOLD)) {
                    panButton = SDL_BUTTON_RIGHT;
                    // Catch up on the movement made before the threshold was crossed.
                    cam.x -= (e.motion.x - rightStartX - e.motion.xrel) / (float)cam.zoom;
                    cam.y -= (e.motion.y - rightStartY - e.motion.yrel) / (float)cam.zoom;
                }
                if (panButton) {
                    cam.x -= e.motion.xrel / (float)cam.zoom;
                    cam.y -= e.motion.yrel / (float)cam.zoom;
                } else if (dragTarget >= 0) {
                    // Follow the mouse, with Snap snapping the corner to multiples of the window's
                    // own tile size (its tileset's, for a tilemap or viewer) so its cells line
                    // up; without, to whole world pixels.
                    Tileset& t = tilesets[dragTarget];
                    float nx = dragTileX + (e.motion.x - dragMouseX) / (float)cam.zoom;
                    float ny = dragTileY + (e.motion.y - dragMouseY) / (float)cam.zoom;
                    const int step = moveSnap ? t.tile : 1;
                    t.x = (int)(std::round(nx / step) * step);
                    t.y = (int)(std::round(ny / step) * step);
                } else if (resizeTarget >= 0) {
                    updateResize(e.motion.x, e.motion.y);
                } else if (paintTarget >= 0 && !lineStroke) {
                    int px, py;
                    worldPixel(e.motion.x, e.motion.y, px, py);
                    Tileset& t = tilesets[paintTarget];
                    if (tool == Tool::Offset)  // shift by the whole drag so far, in world pixels
                        t.offsetTile(offsetTile, offsetOriginal, px - offsetStartX, py - offsetStartY);
                    else if (tool == Tool::TileEdit)
                        t.lineCells(lastPx, lastPy, px, py, emptyStroke ? Tileset::EMPTY_TILE : pickTile);
                    else                             paintPixels(t, lastPx, lastPy, px, py);
                    lastPx = px; lastPy = py;
                }
                layers.dragTo(e.motion.y);
                if (menu.open) menu.hover = menu.itemAt(e.motion.x, e.motion.y);
                if (menuBar.isOpen()) {  // moving to another title opens its menu instead
                    int title = MenuBar::titleAt(e.motion.x, e.motion.y);
                    if (title >= 0) menuBar.open = title;
                }
                break;

            case SDL_MOUSEWHEEL: {
                int mx, my;
                SDL_GetMouseState(&mx, &my);
                if (menuBar.isOpen() || MenuBar::contains(my)) break;
                if (LayersPanel::contains(mx, w) && !menu.open && !panButton &&
                    paintTarget < 0 && dragTarget < 0 && resizeTarget < 0) {  // scroll the list, not zoom
                    int dy = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
                    layers.scrollBy(-dy, h, (int)tilesets.size());
                    break;
                }
                if (DetailsPanel::contains(mx, my, w, h) && !menu.open && !panButton &&
                    paintTarget < 0 && dragTarget < 0 && resizeTarget < 0) {  // scroll the frames
                    int i = findWindow(tilesets, selection);
                    int dy = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
                    int dx = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.x : e.wheel.x;
                    if (i >= 0 && tilesets[i].isViewer())
                        details.scrollBy((dx - dy) * (DetailsPanel::THUMB + DetailsPanel::THUMB_GAP),
                                         w, (int)tilesets[i].frames.size());
                    break;
                }
                float notches = e.wheel.preciseY;
                if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) notches = -notches;
                wheelAccum += notches;
                int steps = (int)wheelAccum;  // truncates toward zero
                if (steps != 0) {
                    wheelAccum -= steps;
                    menu.open = false;
                    cam.zoomAt((float)mx, (float)my, steps);
                    if (paintTarget >= 0) worldPixel(mx, my, lastPx, lastPy);  // no stray line
                    if (dragTarget >= 0) anchorDrag(mx, my);  // old anchor was at the old zoom
                    if (resizeTarget >= 0) updateResize(mx, my);  // the edge follows the mouse
                }
                break;
            }

            case SDL_KEYDOWN:
                if (menuBar.isOpen()) {  // any key closes the menu; Esc does only that
                    menuBar.close();
                    if (e.key.keysym.sym == SDLK_ESCAPE) break;
                }
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE:
                    if (menu.open) menu.open = false;
                    else if (resizeTarget >= 0) resizeTarget = -1;  // cancel the resize drag
                    else if (paintTarget >= 0 && lineStroke) paintTarget = -1;  // or the line
                    else if (!pixelSelection.empty()) pixelSelection.clear();
                    break;
                case SDLK_SPACE:
                    if (!e.key.repeat) spaceTap = true;
                    spaceHeld = true;
                    break;
                case SDLK_c:  // copy the picked tile, which is also the tile menu's
                    if (tool != Tool::TileEdit || e.key.repeat || !(e.key.keysym.mod & KMOD_CTRL)) break;
                    menu.open = false;
                    if (const Tileset* t = findTileset(tilesets, pickTileset)) {
                        std::vector<SDL_Color> px = t->tilePixels(pickTile);
                        if (!px.empty()) copiedTile = px;
                    }
                    break;
                case SDLK_v:
                    if (!(e.key.keysym.mod & KMOD_CTRL)) { setTool(Tool::Move); break; }
                    // Ctrl+V: paste over the picked tile, if the copied one has its size.
                    if (tool != Tool::TileEdit || e.key.repeat) break;
                    menu.open = false;
                    if (Tileset* t = findTileset(tilesets, pickTileset))
                        if (copiedTile.size() == (size_t)t->tile * t->tile)
                            t->setTilePixels(pickTile, copiedTile);
                    break;
                case SDLK_b:      setTool(Tool::Brush); break;
                case SDLK_e:
                    if (!(e.key.keysym.mod & KMOD_CTRL)) setTool(Tool::Eraser);
                    else if (!e.key.repeat)              exportNow(e.key.keysym.mod & KMOD_SHIFT);
                    break;
                case SDLK_d:  // deselect the pixels picked with the magic wand
                    if (!(e.key.keysym.mod & KMOD_CTRL) || e.key.repeat) break;
                    menu.open = false;
                    pixelSelection.clear();
                    break;
                case SDLK_j:  // duplicate the current layer
                    if (!(e.key.keysym.mod & KMOD_CTRL) || e.key.repeat) break;
                    menu.open = false;
                    duplicateSelection();
                    break;
                case SDLK_t:      setTool(Tool::TileEdit); break;
                case SDLK_o:
                    if (!(e.key.keysym.mod & KMOD_CTRL)) setTool(Tool::Offset);
                    else if (!e.key.repeat)              requestOpen({});
                    break;
                case SDLK_f:      setTool(Tool::Fill); break;
                case SDLK_w:
                    if (!(e.key.keysym.mod & KMOD_CTRL)) setTool(Tool::Wand);
                    break;
                case SDLK_r:  // rotate the picked tile, which is also the tile menu's
                    if (tool != Tool::TileEdit || e.key.repeat || (e.key.keysym.mod & KMOD_CTRL)) break;
                    menu.open = false;
                    if (Tileset* t = findTileset(tilesets, pickTileset)) t->rotateTile(pickTile);
                    break;
                case SDLK_g:      showChrome = !showChrome; break;
                case SDLK_n:
                    if ((e.key.keysym.mod & KMOD_CTRL) && !e.key.repeat) requestLeave(Leave::New);
                    break;
                case SDLK_s:
                    if (!(e.key.keysym.mod & KMOD_CTRL) || e.key.repeat) break;
                    if (e.key.keysym.mod & KMOD_SHIFT) saveAs();
                    else                               saveNow();
                    break;
                case SDLK_z:
                    if (e.key.keysym.mod & KMOD_CTRL) stepHistory(e.key.keysym.mod & KMOD_SHIFT);
                    break;
                case SDLK_y:
                    if (e.key.keysym.mod & KMOD_CTRL) stepHistory(true);
                    break;
                case SDLK_F2: {  // rename the current layer in the layers panel
                    int i = findWindow(tilesets, selection);
                    if (i >= 0) {
                        menu.open = false;
                        layers.beginRename(tilesets, i, h);
                    }
                    break;
                }
                case SDLK_BACKSPACE: case SDLK_DELETE:  // clear the selected pixels, if any
                    if (pixelSelection.empty() || paintTarget >= 0) break;  // or mid-stroke
                    menu.open = false;
                    pixelSelection.erasePixels(tilesets);
                    break;
                case SDLK_HOME:   cam.reset(w, h); break;
                case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, +1); break;
                case SDLK_MINUS: case SDLK_KP_MINUS:
                    cam.zoomAt(w / 2.0f, h / 2.0f, -1); break;
                case SDLK_F11: {
                    bool fs = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    break;
                }
                default:
                    if (e.key.keysym.sym >= SDLK_1 && e.key.keysym.sym <= SDLK_8)
                        brushColor = PALETTE[e.key.keysym.sym - SDLK_1];
                    break;
                }
                break;

            case SDL_KEYUP:
                if (e.key.keysym.sym == SDLK_SPACE) {
                    spaceHeld = false;
                    if (spaceTap) toggleAllViewers();
                    spaceTap = false;
                }
                break;
            }
        }

        if (status && SDL_TICKS_PASSED(SDL_GetTicks(), statusUntil)) status = nullptr;

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;

        // Playing animation viewers step through their frames, looping.
        for (Tileset& t : tilesets)
            if (t.isViewer() && t.playing) {
                t.playClock += dt;
                const float frameTime = 1.0f / ANIM_FPS;
                while (t.playClock >= frameTime) {
                    t.playClock -= frameTime;
                    t.frame = (t.frame + 1) % (int)t.frames.size();
                }
            }

        // Arrow-key panning (screen-space speed, so it feels the same at any zoom).
        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        const bool modal = dialog.open || mapDialog.open || delDialog.open || resizeDialog.open ||
                           quitDialog.open;
        if (modal) {  // the dialog takes the button release
            layers.cancelPress();
            resizeTarget = -1;
        }
        // Record a change once it is over: not during a stroke, drag, rename or dialog.
        if (historyPending && !modal && !layers.renaming && !details.editing && paintTarget < 0 &&
            dragTarget < 0 && resizeTarget < 0 && layers.pressed < 0) {
            history.commit(tilesets);
            historyPending = false;
        }
        // Up/Down belong to the dialog and the tile index field; arrows type nothing while
        // renaming, but still don't pan.
        float pan = modal || layers.renaming || details.editing ? 0 : KEY_PAN_SPEED * dt / cam.zoom;
        if (keys[SDL_SCANCODE_LEFT])  cam.x -= pan;
        if (keys[SDL_SCANCODE_RIGHT]) cam.x += pan;
        if (keys[SDL_SCANCODE_UP])    cam.y -= pan;
        if (keys[SDL_SCANCODE_DOWN])  cam.y += pan;

        // What is under the mouse decides the cursor and the brush preview.
        int mx, my, hoverPx, hoverPy;
        SDL_GetMouseState(&mx, &my);
        worldPixel(mx, my, hoverPx, hoverPy);
        const bool menuOpen = menu.open || menuBar.isOpen();
        bool idle = !menuOpen && !modal && !panButton && !spaceHeld &&
                    dragTarget < 0 && resizeTarget < 0 && paintTarget < 0 && layers.pressed < 0;
        bool overUI = MenuBar::contains(my) || Toolbox::contains(mx) || LayersPanel::contains(mx, w) ||  // side panels
                      PropertyBar::contains(mx, my, w) || DetailsPanel::contains(mx, my, w, h);
        Hit hover = idle && !overUI ? hitTest(tilesets, cam, mx, my) : Hit{};
        const bool tileTool = tool == Tool::TileEdit;
        const bool paintTool = tool == Tool::Brush || tool == Tool::Eraser ||
                               tool == Tool::Fill || tool == Tool::Wand;
        const bool offsetTool = tool == Tool::Offset;
        // The window whose canvas the tool would act on: the one being painted, or under an idle
        // mouse (off title bars) the stroke target for brush / eraser / tile edit / offset, else
        // the topmost window.
        // With Alt held, a click picks a color or tile instead.
        const bool picking = (SDL_GetModState() & KMOD_ALT) && canPick() && hover.part == Part::Body;
        bool canAim = idle && !overUI && hover.part != Part::Title && !picking;
        int strokeIndex = canAim && (paintTool || tileTool || offsetTool)
                        ? strokeTarget(hoverPx, hoverPy, hover) : -1;
        int aimIndex = paintTarget >= 0 ? paintTarget
                     : !canAim ? -1
                     : strokeIndex >= 0 ? strokeIndex
                     : hover.part == Part::Body ? hover.index : -1;
        const Tileset* aim = aimIndex >= 0 && !overUI &&
                             tilesets[aimIndex].contains(hoverPx, hoverPy) ? &tilesets[aimIndex] : nullptr;
        // Whether a stroke is (or a click would start one) on the aimed window.
        bool strokeAim = aim && (aimIndex == paintTarget || aimIndex == strokeIndex);
        // Brush / eraser on pixels: a tileset's, or on a tilemap those of the tile its cell shows.
        int srcPx, srcPy;
        bool overTileset = aim && paintTool && strokeAim &&
            (aim->paintable() ||
             aim->sourcePixel(hoverPx, hoverPy, findTileset(tilesets, aim->tilesetId), srcPx, srcPy));
        // Another window where windows overlap, or a tilemap's empty cell / missing tileset.
        bool paintBlocked = aim && paintTool && !overTileset;
        // Select: the window a click would select (by its frame, else by its content pixels).
        const bool hoverFrame = hover.part == Part::Title || hover.part == Part::Border;
        int selectHover = tool != Tool::Move || !idle || overUI ? -1
                        : hoverFrame ? hover.index : pickWindow(tilesets, hoverPx, hoverPy);
        bool pickingTile = aim && aim->paintable() && tileTool;   // TileEdit over a tileset
        bool placingTile = aim && tileTool && strokeAim && canPlaceOn(*aim);  // over a tilemap it can place on
        bool tileBlocked = aim && tileTool && !aim->paintable() && !placingTile;
        // Offset: the tileset and tile being shifted, or that a drag from here would shift.
        const bool offsetting = offsetTool && paintTarget >= 0 && offsetTile >= 0;
        const Tileset* offsetSet = offsetting ? &tilesets[paintTarget]
                                 : aim && offsetTool && strokeAim ? aim : nullptr;
        int offsetShown = offsetting ? offsetTile
                        : offsetSet ? offsetSet->tileIndexAt(hoverPx, hoverPy) : -1;
        bool offsetBlocked = aim && offsetTool && !offsetSet;  // not a tileset, or covered
        SDL_Cursor* want = layers.reordering ? grabCursor
                         : (panButton || spaceHeld || dragTarget >= 0) ? panCursor
                         : resizeTarget >= 0 ? resizeCursor(resizeEdges)
                         : hover.edges ? resizeCursor(hover.edges)
                         : selectHover >= 0 ? grabCursor  // select / move: a drag moves it
                         : offsetSet && offsetShown >= 0 ? panCursor
                         : tileBlocked || paintBlocked || offsetBlocked ? noCursor
                         : picking || overTileset || pickingTile || placingTile ? brushCursor : arrowCursor;
        if (want != curCursor) { SDL_SetCursor(want); curCursor = want; }
        int activeFrame = dragTarget >= 0 ? dragTarget
                        : resizeTarget >= 0 ? resizeTarget
                        : hover.edges || (tool == Tool::Move && hover.part == Part::Title)
                        ? hover.index : -1;

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
        SDL_RenderClear(renderer);
        if (showChrome) {  // the grid steps by the selected window's tile size, if any
            int sel = findWindow(tilesets, selection);
            drawGrid(renderer, cam, w, h, sel >= 0 ? (float)tilesets[sel].tile : GRID_STEP);
        }
        // Upload painted pixels first: tilemaps draw from these textures, maybe before the tileset.
        for (Tileset& t : tilesets)
            if (t.paintable() && t.dirty) {
                SDL_UpdateTexture(t.tex, nullptr, t.pixels.data(), t.w * (int)sizeof(SDL_Color));
                t.dirty = false;
            }
        // Outline a whole tile of window `t` with a `thick`-pixel border.
        auto outlineTile = [&](const Tileset& t, int col, int row, SDL_Color c, int thick) {
            SDL_Rect rc = worldRect(cam, t.x + col * t.tile, t.y + row * t.tile, t.tile, t.tile);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
            for (int k = 0; k < thick && rc.w > 2 * k && rc.h > 2 * k; ++k) {
                SDL_Rect ring{rc.x + k, rc.y + k, rc.w - 2 * k, rc.h - 2 * k};
                SDL_RenderDrawRect(renderer, &ring);
            }
        };
        pixelSelection.prune(tilesets);
        const int selIndex = findWindow(tilesets, selection);
        const Tileset* pickSrc = pickTile >= 0 ? findTileset(tilesets, pickTileset) : nullptr;
        std::vector<SDL_Rect> frames;  // screen frames, back to front, to grey covered borders
        for (const Tileset& t : tilesets) frames.push_back(layoutOf(cam, t).frame);
        const int windowCount = (int)tilesets.size();
        for (int i = 0; i < windowCount; ++i) {
            const Tileset& t = tilesets[i];
            const Tileset* source = t.paintable() ? nullptr : findTileset(tilesets, t.tilesetId);
            drawTileset(renderer, cam, t, source, w, h, i == activeFrame, showChrome,
                        frames.data() + i + 1, windowCount - i - 1);
            // With TileEdit, mark the picked tile in its tileset (drawn here so windows on top
            // still cover it).
            if (tileTool && &t == pickSrc)
                outlineTile(t, pickTile % t.cols(), pickTile / t.cols(), TILE_PICK_COLOR, 2);
            if (showChrome && i != selIndex) pixelSelection.draw(renderer, cam, t, w, h);
        }
        // Those of the current layer go over every window, as the tools reach it when covered.
        if (showChrome && selIndex >= 0) pixelSelection.draw(renderer, cam, tilesets[selIndex], w, h);

        if (offsetSet && offsetShown >= 0) {  // the tile being shifted, or that a drag would shift
            const Tileset& t = *offsetSet;
            outlineTile(t, offsetShown % t.cols(), offsetShown / t.cols(),
                        offsetting ? TILE_PICK_COLOR : SDL_Color{255, 255, 255, 200},
                        offsetting ? 2 : 1);
        }
        if (pickingTile) {  // the tile a click would pick
            int col, row;
            aim->cellAt(hoverPx, hoverPy, col, row);
            outlineTile(*aim, col, row, SDL_Color{255, 255, 255, 200}, 1);
        }
        if (placingTile && emptiesCells(*aim)) {  // the cell a click would empty
            int col, row;
            aim->cellAt(hoverPx, hoverPy, col, row);
            outlineTile(*aim, col, row, SDL_Color{230, 60, 60, 255}, 2);
        } else if (placingTile && pickSrc) {  // ghost of the picked tile in the cell a click would set
            int col, row;
            aim->cellAt(hoverPx, hoverPy, col, row);
            SDL_Rect src = pickSrc->tileRect(pickTile);
            SDL_Rect cell = worldRect(cam, aim->x + col * aim->tile, aim->y + row * aim->tile,
                                      aim->tile, aim->tile);
            SDL_SetTextureAlphaMod(pickSrc->tex, 170);
            SDL_SetTextureColorMod(pickSrc->tex, aim->overlay.r, aim->overlay.g, aim->overlay.b);
            SDL_RenderCopy(renderer, pickSrc->tex, &src, &cell);
            SDL_SetTextureAlphaMod(pickSrc->tex, 255);
            SDL_SetTextureColorMod(pickSrc->tex, 255, 255, 255);
            outlineTile(*aim, col, row, TILE_PICK_COLOR, 1);
        }

        // Selection outlines go over every window, so a selected window underneath stays visible.
        auto outlineWindow = [&](int index, SDL_Color c, int thick) {
            SDL_Rect f = layoutOf(cam, tilesets[index]).frame;
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
            for (int k = 1; k <= thick; ++k) {
                SDL_Rect ring{f.x - k, f.y - k, f.w + 2 * k, f.h + 2 * k};
                SDL_RenderDrawRect(renderer, &ring);
            }
        };
        if (showChrome) {  // G hides the selection outlines too, to see the pixels alone
            if (selectHover >= 0 && selectHover != selIndex)
                outlineWindow(selectHover, SDL_Color{255, 255, 255, 160}, 1);
            if (selIndex >= 0) outlineWindow(selIndex, SELECT_COLOR, 2);
        }
        // Resize preview, while dragging an edge or asking about it: the cropped part of the
        // canvas in red, the new frame outlined, and the new size in tiles.
        auto drawResizePreview = [&](int index, int nx, int ny, int cols, int rows) {
            const Tileset& t = tilesets[index];
            const int nw = cols * t.tile, nh = rows * t.tile;
            const int ax1 = t.x + t.w, ay1 = t.y + t.h, bx1 = nx + nw, by1 = ny + nh;
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 235, 60, 60, 110);
            auto crop = [&](int x0, int y0, int x1, int y1) {
                if (x1 <= x0 || y1 <= y0) return;
                SDL_Rect rc = worldRect(cam, x0, y0, x1 - x0, y1 - y0);
                SDL_RenderFillRect(renderer, &rc);
            };
            const int cx0 = SDL_max(nx, t.x), cx1 = SDL_min(bx1, ax1);  // columns both cover
            crop(t.x, t.y, SDL_min(nx, ax1), ay1);                      // left of the new body
            crop(SDL_max(bx1, t.x), t.y, ax1, ay1);                     // right of it
            crop(cx0, t.y, cx1, SDL_min(ny, ay1));                      // above it
            crop(cx0, SDL_max(by1, t.y), cx1, ay1);                     // below it
            TilesetLayout l = layoutOf(cam, nx, ny, nw, nh);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 220);
            for (int k = 0; k < 2; ++k) {
                SDL_Rect ring{l.frame.x - k, l.frame.y - k, l.frame.w + 2 * k, l.frame.h + 2 * k};
                SDL_RenderDrawRect(renderer, &ring);
            }
            SDL_RenderDrawRect(renderer, &l.body);
            char size[32];
            std::snprintf(size, sizeof size, "%d x %d", cols, rows);
            SDL_Rect tag{l.frame.x + l.frame.w + 6, l.frame.y + l.frame.h + 6,
                         textWidth(size) + 12, TEXT_H + 12};
            SDL_SetRenderDrawColor(renderer, 20, 20, 26, 220);
            SDL_RenderFillRect(renderer, &tag);
            SDL_SetRenderDrawColor(renderer, 240, 240, 245, 255);
            drawText(renderer, size, tag.x + 6, tag.y + 6);
        };
        if (resizeTarget >= 0) {
            drawResizePreview(resizeTarget, resizeX, resizeY, resizeCols, resizeRows);
        } else if (resizeDialog.open) {
            Tileset::Kind kind = resizeDialog.map ? Tileset::Kind::TileMap : Tileset::Kind::Tileset;
            int i = findWindow(tilesets, WindowRef{kind, resizeDialog.id});
            if (i >= 0)
                drawResizePreview(i, resizeDialog.x, resizeDialog.y, resizeDialog.cols, resizeDialog.rows);
        }

        if (paintTarget >= 0 && lineStroke) {  // the pixels releasing the button would paint or erase
            const Tileset& t = tilesets[paintTarget];
            const Tileset* source = t.paintable() ? nullptr : findTileset(tilesets, t.tilesetId);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            // Erasing has no color of its own to show: mark its pixels in translucent white.
            const SDL_Color c = tool == Tool::Eraser ? SDL_Color{255, 255, 255, 140} : t.overlaid(brushColor);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
            Tileset::forLine(lineStartX, lineStartY, hoverPx, hoverPy, [&](int px, int py) {
                int tx, ty;
                if (t.paintable() ? !t.contains(px, py) : !t.sourcePixel(px, py, source, tx, ty)) return;
                SDL_Rect rc = worldRect(cam, px, py, 1, 1);
                SDL_RenderFillRect(renderer, &rc);
            });
        }
        if (overTileset) {  // outline the pixel the tool would paint (white for the eraser), or the wand start from
            SDL_Rect px = worldRect(cam, hoverPx, hoverPy, 1, 1);
            SDL_Color c = tool == Tool::Eraser || tool == Tool::Wand ? SDL_Color{255, 255, 255, 255} : brushColor;
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, 200);
            if (cam.zoom >= 3) SDL_RenderDrawRect(renderer, &px);
            else               SDL_RenderFillRect(renderer, &px);
        }

        int toolHover   = !menuOpen && !modal ? Toolbox::buttonAt(mx, my) : -1;
        int swatchHover = !menuOpen && !modal ? Toolbox::swatchAt(mx, my) : -1;
        Toolbox::draw(renderer, h, tool, toolHover, swatchHover, brushColor);
        PropertyBar::draw(renderer, w, tool, fillContiguous, fillScope, moveSnap,
                          !menuOpen && !modal ? PropertyBar::itemAt(tool, mx, my) : -1);
        int layerHover = !menuOpen && !modal && !layers.reordering
                       ? layers.layerAt(mx, my, w, h, (int)tilesets.size()) : -1;
        layers.draw(renderer, w, h, tilesets, layerHover, selIndex, my,
                    !menuOpen && !modal && !layers.reordering && LayersPanel::overDelete(mx, my, w),
                    LayersPanel::overOverlay(mx, w));
        details.draw(renderer, w, h, tilesets, selIndex, mx, my, idle);
        drawHud(renderer, cam.zoom, brushColor, tileTool, pickSrc, pickTile, status, statusError);
        if (menu.open) menu.draw(renderer);
        menuBar.draw(renderer, w, mx, my, !menu.open && !modal && !panButton && paintTarget < 0 &&
                     dragTarget < 0 && resizeTarget < 0, history.canUndo(), history.canRedo());
        if (dialog.open) dialog.draw(renderer, w, h);
        if (mapDialog.open) mapDialog.draw(renderer, w, h);
        if (delDialog.open) delDialog.draw(renderer, w, h);
        if (resizeDialog.open) resizeDialog.draw(renderer, w, h);
        if (quitDialog.open) quitDialog.draw(renderer, w, h);
        SDL_RenderPresent(renderer);
    }

    for (Tileset& t : tilesets) SDL_DestroyTexture(t.tex);
    quitText();
    SDL_FreeCursor(sizeNESWCursor);
    SDL_FreeCursor(sizeNWSECursor);
    SDL_FreeCursor(sizeNSCursor);
    SDL_FreeCursor(sizeWECursor);
    SDL_FreeCursor(noCursor);
    SDL_FreeCursor(grabCursor);
    SDL_FreeCursor(brushCursor);
    SDL_FreeCursor(panCursor);
    SDL_FreeCursor(arrowCursor);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
