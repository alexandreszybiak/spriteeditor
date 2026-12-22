// The pixels picked with the magic wand.
#pragma once
#include <SDL.h>
#include <vector>
#include "camera.h"
#include "tileset.h"

// A set of tileset pixels. Tilemaps and animation viewers have no pixels of their own: what is
// picked through one is the tileset pixels it shows, which every window showing them outlines.
// Tilesets are referred to by id, so the selection survives reordering and moving windows.
struct PixelSelection {
    bool empty() const { return areas.empty(); }
    void clear() { areas.clear(); }

    // Add pixels of tileset `t`, given as indices into its `pixels`.
    void add(const Tileset& t, const std::vector<int>& indices);

    // Forget the pixels of tilesets that are gone or whose size changed.
    void prune(const std::vector<Tileset>& sets);

    // Make the selected pixels transparent. They stay selected.
    void erasePixels(std::vector<Tileset>& sets) const;

    // Outline the selected pixels window `t` shows, on a screen of sw x sh, with moving dashes.
    void draw(SDL_Renderer* r, const Camera& cam, const Tileset& t, int sw, int sh) const;

private:
    // An edge between a selected and an unselected pixel of the same tile, `len` pixels long,
    // going right or (if `vertical`) down from corner (x, y) of the tile.
    struct Run { int x, y, len; bool vertical; };
    struct Area {
        int tilesetId = 0, w = 0, h = 0, tile = 1;  // the tileset, and its size when selected
        std::vector<Uint8> mask;                    // per pixel: 1 if selected
        std::vector<int> counts;                    // per tile: how many are
        std::vector<std::vector<Run>> runs;         // per tile: the edges inside it
        // Whether pixel (px, py) of tile `index` is selected; false if there is no such tile.
        bool has(int index, int px, int py) const {
            if (index < 0 || index >= (int)counts.size() || !counts[index]) return false;
            const int cols = w / tile;
            return mask[(size_t)(index / cols * tile + py) * w + index % cols * tile + px] != 0;
        }
        bool matches(const Tileset& t) const { return t.w == w && t.h == h && t.tile == tile; }
        void findEdges();  // fill `counts` and `runs` from `mask`
    };
    std::vector<Area> areas;  // one per tileset with selected pixels
};
