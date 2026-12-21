// SpriteEditor: infinite grid canvas with pan, zoom and pixel tilesets you can paint in.
// Controls:
//   Pan:     middle-drag, right-drag, or hold Space + left-drag; arrow keys
//   Zoom:    integer levels 1x-8x; mouse wheel (around the cursor); +/- keys (around screen center)
//   Menu:    right-click (without dragging) > Add Tileset, which asks for the tile size and the
//            tileset size in tiles (Tab / click: next field, Up/Down: +-1, Enter: create, Esc: cancel)
//            right-click > Add TileMap, which asks which existing tileset the tilemap uses
//            (Up/Down or click: select, double-click / Enter: create, Esc: cancel) and its
//            width and height in cells (type digits; Tab / click: next field)
//            right-click > Add AnimationViewer, which asks for a tileset the same way; the viewer
//            (red frame) is one tile of that tileset in size and shows the tile of its current
//            frame. While selected, it shows a button bar under its frame, in the frame's color:
//            previous frame, play (loops through the frames at ANIM_FPS), stop (stays on the
//            frame shown), next frame (previous / next wrap around), + (adds an empty frame
//            after the current one and shows it), and the frame counter. Previous, next and +
//            stop playback
//   Tools:   toolbox on the left edge; V: select, B: brush, E: eraser, T: tile edit, O: offset
//   View:    G hides or shows the grids (world and tile), window frames and the
//            selection outline, to see the pixels alone
//   Select:  left-click a tileset or tilemap's pixels to make it the current selection; clicks
//            on transparent pixels go through to the windows underneath, on nothing deselect.
//            With any tool, a left-click on a window's frame (title bar or border) selects it
//   Grid:    steps by the selected window's tile size (16 with nothing selected)
//   Layers:  panel on the right edge lists every tileset and tilemap, front to back, with the
//            current selection highlighted; click a row to select it, mouse wheel to scroll.
//            Drag a row up or down and drop it between two others to change the layer order.
//            F2 renames the current selection in its row (Enter / click elsewhere: save,
//            Esc: cancel; letters, digits, space and '-').
//            Delete removes the current selection. A tileset or tilemap asks first (Enter /
//            Delete: delete, Esc: cancel); a tileset takes with it every tilemap and animation
//            viewer that uses it
//   Colors:  palette below the tools in the toolbox: click a swatch, or press 1-8
//   Paint:   left-drag inside the current selection (brush paints, eraser clears to transparent);
//            inside a tilemap, paints the tileset tile each cell shows (empty cells are skipped).
//            The selection can be painted even where other windows cover it; another window
//            only where no other window overlaps it, which makes it the current selection
//   Tiles:   with tile edit, left-click a tile in a tileset to pick it, then left-drag inside a
//            tilemap that uses that tileset to place it (same rule as Paint: the selected
//            tilemap even where covered, another only where nothing overlaps it), or click an
//            animation viewer that uses it to set its current frame to that tile
//   Offset:  left-drag inside a tile of a tileset to shift that tile's pixels with the mouse,
//            wrapping around within the tile; the rest of the tileset is untouched (same rule
//            as Paint for which tileset it acts on)
//   Save:    Ctrl+S saves the view (center and zoom) and every tileset and tilemap (content,
//            name, position, order) to
//            saves/project.sprs next to the exe, overwriting the last save; it is loaded at startup
//   Quit:    Esc (closes the menu first) or closing the window. With unsaved changes (to the
//            windows; the view does not count) a dialog asks first: Save (Enter) saves then
//            quits, Discard quits without saving, Cancel (Esc) goes back to editing
//   Home:   reset view        F11: toggle fullscreen
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "camera.h"
#include "config.h"
#include "dialogs.h"
#include "grid.h"
#include "layers_panel.h"
#include "menu.h"
#include "save.h"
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
    SDL_Cursor* curCursor   = arrowCursor;

    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    Camera cam;
    cam.reset(w, h);

    std::vector<Tileset> tilesets;  // tilesets and tilemaps, back to front: the last is on top
    int nextTilesetId = 1;
    int nextTileMapId = 1;
    int nextViewerId = 1;  // AnimationViewer windows
    const std::string saveFile = savePath();
    SavedView savedView;
    if (loadProject(renderer, saveFile, tilesets, savedView, nextTilesetId, nextTileMapId,
                    nextViewerId)) {
        std::printf("Loaded %s\n", saveFile.c_str());
        if (savedView.zoom > 0) {  // put the saved center point at the screen center
            cam.zoom = savedView.zoom;
            cam.x = savedView.centerX - w / 2.0f / cam.zoom;
            cam.y = savedView.centerY - h / 2.0f / cam.zoom;
        }
    }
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
    ContextMenu menu;
    LayersPanel layers;
    NewTilesetDialog dialog;
    NewTileMapDialog mapDialog;
    DeleteDialog delDialog;
    QuitDialog quitDialog;
    SDL_StopTextInput();  // SDL starts with text input on; only the dialog needs it
    SDL_Color brushColor = PALETTE[1];
    Tool tool = Tool::Brush;
    auto paintColor = [&] { return tool == Tool::Eraser ? ERASE_COLOR : brushColor; };
    WindowRef selection;   // CurrentSelection: the window picked with the Select tool, if any
    int pickTileset = 0;  // TileEdit: id of the tileset the picked tile is from, 0 if none picked
    int pickTile = -1;     // and the tile's index in it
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
    // TileEdit paints only on tilemaps (cells) and animation viewers (their current frame) that
    // use the tileset the picked tile comes from.
    auto canPlaceOn = [&](const Tileset& t) {
        return !t.paintable() && pickTile >= 0 && t.tilesetId == pickTileset;
    };
    // Window a Brush / Eraser / TileEdit / Offset stroke starting at world pixel (wx, wy) acts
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

    bool running = true;
    bool spaceHeld = false;
    bool showChrome = true;        // G: show the grids and window frames
    Uint8 panButton = 0;           // mouse button currently panning, 0 if none
    bool rightDown = false;        // right button held but not (yet) panning
    int rightStartX = 0, rightStartY = 0;
    int paintTarget = -1;          // tileset being painted, -1 if not painting
    int lastPx = 0, lastPy = 0;    // last painted world pixel
    // Offset tool, while dragging in tileset `paintTarget`: the tile being shifted, the world
    // pixel the drag started on, and the tile's pixels as they were then (the shift is always
    // applied to these, so dragging back restores the tile exactly).
    int offsetTile = -1;
    int offsetStartX = 0, offsetStartY = 0;
    std::vector<SDL_Color> offsetOriginal;
    int dragTarget = -1;           // tileset being moved by its title bar, -1 if none
    int dragTileX = 0, dragTileY = 0;    // its world position when the drag (re)started
    int dragMouseX = 0, dragMouseY = 0;  // mouse screen position at that moment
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
        layers.cancelPress();
        layers.scrollBy(0, h, (int)tilesets.size());  // keep the list in range
    };

    // Ctrl+S, and Save in the quit dialog: write the save file and say how it went in the HUD.
    auto saveNow = [&] {
        SavedView view{cam.toWorldX(w / 2.0f), cam.toWorldY(h / 2.0f), cam.zoom};
        bool ok = saveProject(saveFile, tilesets, view);
        if (ok) savedSnapshot = projectSnapshot(tilesets);
        flashStatus(ok ? "SAVED" : "SAVE FAILED", !ok);
        return ok;
    };

    // Esc or closing the window: quit at once if everything is saved, else ask first.
    auto requestQuit = [&] {
        if (layers.renaming) layers.endRename(tilesets, true);  // keep a name being typed
        if (projectSnapshot(tilesets) == savedSnapshot) { running = false; return; }
        dialog.close(); mapDialog.close(); delDialog.close();  // one dialog at a time
        menu.open = false;
        paintTarget = -1;
        dragTarget = -1;
        quitDialog.show();
    };

    // The selected AnimationViewer's button bar: its window index, with the window's layout in
    // `l`, when shown (hidden with the frames by G); else -1.
    auto viewerBar = [&](TilesetLayout& l) {
        int i = findWindow(tilesets, selection);
        if (!showChrome || i < 0 || !tilesets[i].isViewer()) return -1;
        l = layoutOf(cam, tilesets[i]);
        return i;
    };
    auto overViewerBar = [&](int sx, int sy) {
        TilesetLayout l;
        SDL_Point p{sx, sy};
        int i = viewerBar(l);
        if (i < 0) return false;
        SDL_Rect b = ViewerBar::bar(l, tilesets[i]);
        return (bool)SDL_PointInRect(&p, &b);
    };
    // A click on the bar's button `b`: play from the current frame, stop on it, step to the
    // previous / next frame (wrapping around), or add an empty frame after the current one and
    // show it. Stepping or adding stops playback, to show the frame chosen.
    auto viewerButton = [&](Tileset& v, int b) {
        const int n = (int)v.frames.size();
        if (b == ViewerBar::PLAY) {
            if (!v.playing) { v.playing = true; v.playClock = 0; }
            return;
        }
        v.playing = false;
        if (b == ViewerBar::PREV) v.frame = (v.frame + n - 1) % n;
        else if (b == ViewerBar::NEXT) v.frame = (v.frame + 1) % n;
        else if (b == ViewerBar::ADD && n < MAX_FRAMES) {
            v.frames.insert(v.frames.begin() + v.frame + 1, Tileset::EMPTY_TILE);
            ++v.frame;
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

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (quitDialog.open) {  // modal too, same rules as the dialogs below
                using Action = QuitDialog::Action;
                Action act = Action::None;
                bool consumed = true;
                switch (e.type) {
                case SDL_KEYDOWN:  // a held Esc, still repeating, must not cancel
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
                if (act == Action::Save) {
                    if (saveNow()) running = false;  // a failed save stays open, shown in the HUD
                    quitDialog.close();
                } else if (act == Action::Discard) {
                    running = false;
                    quitDialog.close();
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
                case SDL_KEYDOWN:  // a held Delete key, still repeating, must not confirm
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
                requestQuit();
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
                if (menu.open) {
                    // Any click while the menu is open is consumed: run the item or dismiss.
                    if (e.button.button == SDL_BUTTON_LEFT) {
                        // The dialogs keep the clicked world point; the new window's corner is
                        // snapped to its tile size once that is known (see snapToTile).
                        int item = menu.itemAt(mx, my);
                        int cx = (int)std::floor(menu.wx), cy = (int)std::floor(menu.wy);
                        if (item == 0)
                            dialog.show(cx, cy);  // asks for the size; the dialog creates it
                        else if (item == 1 || item == 2)  // asks for the tileset to use
                            mapDialog.show(cx, cy, tilesets, item == 2);
                        menu.open = false;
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
                if (LayersPanel::contains(mx, w)) {  // so does the layers panel
                    int i = layers.layerAt(mx, my, w, h, (int)tilesets.size());
                    if (e.button.button == SDL_BUTTON_LEFT && i >= 0) {
                        selection = WindowRef{tilesets[i].kind, tilesets[i].id};
                        layers.press(i, my);  // dragging the row then reorders the layers
                    }
                    break;
                }
                if (overViewerBar(mx, my)) {  // and the viewer's button bar
                    TilesetLayout l;
                    int v = viewerBar(l);
                    int b = ViewerBar::buttonAt(l, mx, my);
                    if (e.button.button == SDL_BUTTON_LEFT && b >= 0) viewerButton(tilesets[v], b);
                    break;
                }

                if (e.button.button == SDL_BUTTON_MIDDLE ||
                    (e.button.button == SDL_BUTTON_LEFT && spaceHeld)) {
                    panButton = e.button.button;
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    rightDown = true;  // becomes a pan once it moves, otherwise opens the menu
                    rightStartX = mx; rightStartY = my;
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    Hit hit = hitTest(tilesets, cam, mx, my);
                    // A click on a window's frame (title bar or border) selects it, with any
                    // tool, without changing the layer order; the title bar drags it.
                    const bool onFrame = hit.part == Part::Title || hit.part == Part::Border;
                    if (onFrame)
                        selection = WindowRef{tilesets[hit.index].kind, tilesets[hit.index].id};
                    if (tool == Tool::Select && !onFrame) {
                        // Select by content pixels, through transparent ones; leaves the window
                        // order alone so a window underneath can be selected without raising it.
                        int px, py;
                        worldPixel(mx, my, px, py);
                        int i = pickWindow(tilesets, px, py);
                        selection = i >= 0 ? WindowRef{tilesets[i].kind, tilesets[i].id} : WindowRef{};
                        break;
                    }
                    if (tool == Tool::Brush || tool == Tool::Eraser || tool == Tool::TileEdit ||
                        tool == Tool::Offset) {
                        // Start a stroke on the current layer, or on a window it is allowed to
                        // switch to; the window stays where it is in the window order.
                        int px, py;
                        worldPixel(mx, my, px, py);
                        int target = strokeTarget(px, py, hit);
                        if (target >= 0) {
                            Tileset& t = tilesets[target];
                            selection = WindowRef{t.kind, t.id};
                            paintTarget = target;
                            if (tool == Tool::Offset) {  // remember the tile as it is now
                                offsetTile = t.tileIndexAt(px, py);
                                offsetOriginal = t.tilePixels(offsetTile);
                                offsetStartX = px; offsetStartY = py;
                            }
                            else if (tool == Tool::TileEdit) t.lineCells(px, py, px, py, pickTile);
                            else                             paintPixels(t, px, py, px, py);
                            lastPx = px; lastPy = py;
                            break;
                        }
                    }
                    if (hit.index < 0) break;
                    // The window keeps its place in the layer order.
                    if (hit.part == Part::Title) {
                        dragTarget = hit.index;
                        anchorDrag(mx, my);
                    } else if (hit.part == Part::Body) {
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
                    menu.show(e.button.x, e.button.y, px, py, w, h);
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    paintTarget = -1;
                    dragTarget = -1;
                    layers.release(tilesets, e.button.y);
                }
                break;

            case SDL_MOUSEMOTION:
                if (rightDown && !panButton && paintTarget < 0 && dragTarget < 0 &&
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
                    // Follow the mouse, snapping the corner to multiples of the window's own tile
                    // size (its tileset's, for a tilemap or viewer) so its cells line up.
                    Tileset& t = tilesets[dragTarget];
                    float nx = dragTileX + (e.motion.x - dragMouseX) / (float)cam.zoom;
                    float ny = dragTileY + (e.motion.y - dragMouseY) / (float)cam.zoom;
                    t.x = (int)(std::round(nx / t.tile) * t.tile);
                    t.y = (int)(std::round(ny / t.tile) * t.tile);
                } else if (paintTarget >= 0) {
                    int px, py;
                    worldPixel(e.motion.x, e.motion.y, px, py);
                    Tileset& t = tilesets[paintTarget];
                    if (tool == Tool::Offset)  // shift by the whole drag so far, in world pixels
                        t.offsetTile(offsetTile, offsetOriginal, px - offsetStartX, py - offsetStartY);
                    else if (tool == Tool::TileEdit) t.lineCells(lastPx, lastPy, px, py, pickTile);
                    else                             paintPixels(t, lastPx, lastPy, px, py);
                    lastPx = px; lastPy = py;
                }
                layers.dragTo(e.motion.y);
                if (menu.open) menu.hover = menu.itemAt(e.motion.x, e.motion.y);
                break;

            case SDL_MOUSEWHEEL: {
                int mx, my;
                SDL_GetMouseState(&mx, &my);
                if (LayersPanel::contains(mx, w) && !menu.open && !panButton &&
                    paintTarget < 0 && dragTarget < 0) {  // scroll the list instead of zooming
                    int dy = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
                    layers.scrollBy(-dy, h, (int)tilesets.size());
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
                }
                break;
            }

            case SDL_KEYDOWN:
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE:
                    if (menu.open) menu.open = false;
                    else requestQuit();
                    break;
                case SDLK_SPACE:  spaceHeld = true; break;
                case SDLK_v:      setTool(Tool::Select); break;
                case SDLK_b:      setTool(Tool::Brush); break;
                case SDLK_e:      setTool(Tool::Eraser); break;
                case SDLK_t:      setTool(Tool::TileEdit); break;
                case SDLK_o:      setTool(Tool::Offset); break;
                case SDLK_g:      showChrome = !showChrome; break;
                case SDLK_s:
                    if (e.key.keysym.mod & KMOD_CTRL) saveNow();
                    break;
                case SDLK_F2: {  // rename the current layer in the layers panel
                    int i = findWindow(tilesets, selection);
                    if (i >= 0) {
                        menu.open = false;
                        layers.beginRename(tilesets, i, h);
                    }
                    break;
                }
                case SDLK_DELETE: {  // delete the current selection; a tileset or tilemap asks first
                    int i = findWindow(tilesets, selection);
                    if (i < 0) break;
                    menu.open = false;
                    if (tilesets[i].paintable() || tilesets[i].isMap()) delDialog.show(tilesets, i);
                    else                                                removeWindow(i);
                    break;
                }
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
                if (e.key.keysym.sym == SDLK_SPACE) spaceHeld = false;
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
        const bool modal = dialog.open || mapDialog.open || delDialog.open || quitDialog.open;
        if (modal) layers.cancelPress();  // the dialog takes the button release
        // Up/Down belong to the dialog; arrows type nothing while renaming, but still don't pan.
        float pan = modal || layers.renaming ? 0 : KEY_PAN_SPEED * dt / cam.zoom;
        if (keys[SDL_SCANCODE_LEFT])  cam.x -= pan;
        if (keys[SDL_SCANCODE_RIGHT]) cam.x += pan;
        if (keys[SDL_SCANCODE_UP])    cam.y -= pan;
        if (keys[SDL_SCANCODE_DOWN])  cam.y += pan;

        // What is under the mouse decides the cursor and the brush preview.
        int mx, my, hoverPx, hoverPy;
        SDL_GetMouseState(&mx, &my);
        worldPixel(mx, my, hoverPx, hoverPy);
        bool idle = !menu.open && !modal && !panButton && !spaceHeld &&
                    dragTarget < 0 && paintTarget < 0 && layers.pressed < 0;
        bool overUI = Toolbox::contains(mx) || LayersPanel::contains(mx, w) ||  // side panels
                      overViewerBar(mx, my);
        Hit hover = idle && !overUI ? hitTest(tilesets, cam, mx, my) : Hit{};
        const bool tileTool = tool == Tool::TileEdit;
        const bool paintTool = tool == Tool::Brush || tool == Tool::Eraser;
        const bool offsetTool = tool == Tool::Offset;
        // The window whose canvas the tool would act on: the one being painted, or under an idle
        // mouse (off title bars) the stroke target for brush / eraser / tile edit / offset, else
        // the topmost window.
        bool canAim = idle && !overUI && hover.part != Part::Title;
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
        int selectHover = tool != Tool::Select || !idle || overUI ? -1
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
                         : hover.part == Part::Title ? grabCursor
                         : offsetSet && offsetShown >= 0 ? panCursor
                         : tileBlocked || paintBlocked || offsetBlocked ? noCursor
                         : overTileset || pickingTile || placingTile ? brushCursor : arrowCursor;
        if (want != curCursor) { SDL_SetCursor(want); curCursor = want; }
        int activeFrame = dragTarget >= 0 ? dragTarget
                        : hover.part == Part::Title ? hover.index : -1;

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
        const Tileset* pickSrc = pickTile >= 0 ? findTileset(tilesets, pickTileset) : nullptr;
        for (int i = 0; i < (int)tilesets.size(); ++i) {
            const Tileset& t = tilesets[i];
            const Tileset* source = t.paintable() ? nullptr : findTileset(tilesets, t.tilesetId);
            drawTileset(renderer, cam, t, source, w, h, i == activeFrame, showChrome);
            // With TileEdit, mark the picked tile in its tileset (drawn here so windows on top
            // still cover it).
            if (tileTool && &t == pickSrc)
                outlineTile(t, pickTile % t.cols(), pickTile / t.cols(), TILE_PICK_COLOR, 2);
        }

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
        if (placingTile && pickSrc) {  // ghost of the picked tile in the cell a click would set
            int col, row;
            aim->cellAt(hoverPx, hoverPy, col, row);
            SDL_Rect src = pickSrc->tileRect(pickTile);
            SDL_Rect cell = worldRect(cam, aim->x + col * aim->tile, aim->y + row * aim->tile,
                                      aim->tile, aim->tile);
            SDL_SetTextureAlphaMod(pickSrc->tex, 170);
            SDL_RenderCopy(renderer, pickSrc->tex, &src, &cell);
            SDL_SetTextureAlphaMod(pickSrc->tex, 255);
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
        int selIndex = findWindow(tilesets, selection);
        if (showChrome) {  // G hides the selection outlines too, to see the pixels alone
            if (selectHover >= 0 && selectHover != selIndex)
                outlineWindow(selectHover, SDL_Color{255, 255, 255, 160}, 1);
            if (selIndex >= 0) outlineWindow(selIndex, SELECT_COLOR, 2);
        }
        TilesetLayout barLayout;
        int barViewer = viewerBar(barLayout);
        if (barViewer >= 0)
            ViewerBar::draw(renderer, barLayout, tilesets[barViewer],
                            idle ? ViewerBar::buttonAt(barLayout, mx, my) : -1);

        if (overTileset) {  // outline the pixel the tool would paint (white for the eraser)
            SDL_Rect px = worldRect(cam, hoverPx, hoverPy, 1, 1);
            SDL_Color c = tool == Tool::Eraser ? SDL_Color{255, 255, 255, 255} : brushColor;
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, 200);
            if (cam.zoom >= 3) SDL_RenderDrawRect(renderer, &px);
            else               SDL_RenderFillRect(renderer, &px);
        }

        int toolHover   = !menu.open && !modal ? Toolbox::buttonAt(mx, my) : -1;
        int swatchHover = !menu.open && !modal ? Toolbox::swatchAt(mx, my) : -1;
        Toolbox::draw(renderer, h, tool, toolHover, swatchHover, brushColor);
        int layerHover = !menu.open && !modal && !layers.reordering
                       ? layers.layerAt(mx, my, w, h, (int)tilesets.size()) : -1;
        layers.draw(renderer, w, h, tilesets, layerHover, selIndex, my);
        drawHud(renderer, cam.zoom, brushColor, tileTool, pickSrc, pickTile, status, statusError);
        if (menu.open) menu.draw(renderer);
        if (dialog.open) dialog.draw(renderer, w, h);
        if (mapDialog.open) mapDialog.draw(renderer, w, h);
        if (delDialog.open) delDialog.draw(renderer, w, h);
        if (quitDialog.open) quitDialog.draw(renderer, w, h);
        SDL_RenderPresent(renderer);
    }

    for (Tileset& t : tilesets) SDL_DestroyTexture(t.tex);
    quitText();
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
