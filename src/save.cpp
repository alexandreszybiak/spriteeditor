#include "save.h"
#include "config.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <utility>

namespace fs = std::filesystem;

// File layout, all integers little-endian:
//   "SPRS", u32 version,
//   version 2 and up: f32 view center x, f32 view center y (IEEE bits as u32), i32 zoom,
//   u32 window count, then per window, back to front:
//   u8 kind (0 Tileset, 1 TileMap, 2 AnimationViewer from version 3), i32 id, u32 name length,
//   name bytes (UTF-8), i32 x, y, w, h, tile, from version 5 the overlay color (u8 r, g, b;
//   white before), then
//     Tileset: w * h RGBA pixels, 4 bytes each, row by row
//     TileMap: i32 tileset id, then cols * rows i32 tile indices, row by row (-1: empty)
//     AnimationViewer: i32 tileset id (w and h equal tile), then from version 4 u32 frame count
//       (1 to MAX_FRAMES) and one i32 tile index per frame (-1: empty); before, one empty frame
static const char MAGIC[4] = {'S', 'P', 'R', 'S'};
constexpr uint32_t VERSION = 5;  // 1: no view; 2: no AnimationViewer; 3: no frames; 4: no overlay
constexpr uint32_t MAX_NAME = 256;  // bytes; far more than the rename field allows

namespace {

struct Writer {
    std::vector<unsigned char> buf;
    void bytes(const void* p, size_t n) {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        buf.insert(buf.end(), b, b + n);
    }
    void u8(uint8_t v) { bytes(&v, 1); }
    void u32(uint32_t v) {
        unsigned char b[4] = {(unsigned char)v, (unsigned char)(v >> 8),
                              (unsigned char)(v >> 16), (unsigned char)(v >> 24)};
        bytes(b, 4);
    }
    void i32(int v) { u32((uint32_t)v); }
    void f32(float v) { uint32_t bits; std::memcpy(&bits, &v, 4); u32(bits); }
};

struct Reader {
    std::ifstream in;
    bool ok = true;  // false once a read runs past the end of the file
    void bytes(void* p, size_t n) {
        if (ok && !in.read(static_cast<char*>(p), (std::streamsize)n)) ok = false;
    }
    uint8_t u8() { uint8_t v = 0; bytes(&v, 1); return v; }
    uint32_t u32() {
        unsigned char b[4] = {};
        bytes(b, 4);
        return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    }
    int i32() { return (int)u32(); }
    float f32() { uint32_t bits = u32(); float v; std::memcpy(&v, &bits, 4); return v; }
};

// The window count and every window, back to front, as laid out in the file.
void writeWindows(Writer& w, const std::vector<Tileset>& sets) {
    w.u32((uint32_t)sets.size());
    for (const Tileset& t : sets) {
        w.u8((uint8_t)t.kind);  // Kind's order matches the kind byte
        w.i32(t.id);
        w.u32((uint32_t)t.name.size());
        w.bytes(t.name.data(), t.name.size());
        w.i32(t.x); w.i32(t.y); w.i32(t.w); w.i32(t.h); w.i32(t.tile);
        w.u8(t.overlay.r); w.u8(t.overlay.g); w.u8(t.overlay.b);
        if (t.paintable()) {
            static_assert(sizeof(SDL_Color) == 4, "pixels are written as 4-byte RGBA");
            w.bytes(t.pixels.data(), t.pixels.size() * sizeof(SDL_Color));
        } else {
            w.i32(t.tilesetId);
            if (t.isViewer()) {
                w.u32((uint32_t)t.frames.size());
                for (int index : t.frames) w.i32(index);
            } else {
                for (int index : t.tiles) w.i32(index);
            }
        }
    }
}

}  // namespace

std::vector<unsigned char> projectSnapshot(const std::vector<Tileset>& sets) {
    Writer w;
    writeWindows(w, sets);
    return std::move(w.buf);
}

bool saveProject(const std::string& path, const std::vector<Tileset>& sets, const SavedView& view) {
    std::error_code ec;
    fs::path target = fs::u8path(path);
    fs::create_directories(target.parent_path(), ec);
    if (ec) {
        std::fprintf(stderr, "Save failed: cannot create %s: %s\n",
                     target.parent_path().u8string().c_str(), ec.message().c_str());
        return false;
    }
    fs::path tmp = target;
    tmp += ".tmp";

    Writer w;
    w.bytes(MAGIC, 4);
    w.u32(VERSION);
    w.f32(view.centerX); w.f32(view.centerY); w.i32(view.zoom);
    writeWindows(w, sets);

    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::fprintf(stderr, "Save failed: cannot write %s\n", tmp.u8string().c_str());
        return false;
    }
    out.write(reinterpret_cast<const char*>(w.buf.data()), (std::streamsize)w.buf.size());
    out.close();
    if (!out) {
        std::fprintf(stderr, "Save failed: error writing %s\n", tmp.u8string().c_str());
        fs::remove(tmp, ec);
        return false;
    }
    fs::rename(tmp, target, ec);  // replaces the previous save
    if (ec) {
        std::fprintf(stderr, "Save failed: cannot replace %s: %s\n",
                     target.u8string().c_str(), ec.message().c_str());
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

bool loadProject(SDL_Renderer* r, const std::string& path, std::vector<Tileset>& sets,
                 SavedView& view, int& nextTilesetId, int& nextTileMapId, int& nextViewerId) {
    sets.clear();
    fs::path file = fs::u8path(path);
    std::error_code ec;
    if (!fs::exists(file, ec)) return false;  // nothing saved yet

    Reader rd;
    rd.in.open(file, std::ios::binary);
    std::vector<Tileset> loaded;
    // Log why the file is rejected, drop what was read so far and start empty.
    auto fail = [&](const char* why) {
        std::fprintf(stderr, "Cannot load %s: %s\n", file.u8string().c_str(), why);
        for (Tileset& t : loaded) SDL_DestroyTexture(t.tex);
        return false;
    };
    if (!rd.in) return fail("cannot open the file");

    char magic[4] = {};
    rd.bytes(magic, 4);
    if (!rd.ok || !std::equal(magic, magic + 4, MAGIC)) return fail("not a SpriteEditor save");
    uint32_t version = rd.u32();
    if (version < 1 || version > VERSION) return fail("unsupported save version");
    SavedView v;
    if (version >= 2) {
        v.centerX = rd.f32(); v.centerY = rd.f32(); v.zoom = rd.i32();
        if (!std::isfinite(v.centerX) || !std::isfinite(v.centerY)) return fail("bad view position");
        v.zoom = SDL_clamp(v.zoom, MIN_ZOOM, MAX_ZOOM);
    }
    uint32_t count = rd.u32();
    if (!rd.ok) return fail("file is truncated");

    std::set<std::pair<int, int>> ids;  // (kind, id), to catch duplicates
    int maxTileset = 0, maxTileMap = 0, maxViewer = 0;
    for (uint32_t n = 0; n < count; ++n) {
        Tileset t;
        uint8_t kind = rd.u8();
        if (kind > (version >= 3 ? 2 : 1)) return fail("unknown window kind");
        t.kind = (Tileset::Kind)kind;
        t.id = rd.i32();
        uint32_t nameLen = rd.u32();
        if (!rd.ok) return fail("file is truncated");
        if (nameLen > MAX_NAME) return fail("window name is too long");
        t.name.resize(nameLen);
        rd.bytes(&t.name[0], nameLen);
        t.x = rd.i32(); t.y = rd.i32(); t.w = rd.i32(); t.h = rd.i32(); t.tile = rd.i32();
        if (version >= 5) { t.overlay.r = rd.u8(); t.overlay.g = rd.u8(); t.overlay.b = rd.u8(); }
        if (!rd.ok) return fail("file is truncated");

        if (t.id < 1 || !ids.insert({kind, t.id}).second) return fail("bad or duplicate window id");
        if (t.tile < 1 || t.tile > MAX_TILE_SIZE) return fail("bad tile size");
        if (t.w < t.tile || t.h < t.tile || t.w % t.tile || t.h % t.tile)
            return fail("window size is not a whole number of tiles");
        if (t.cols() > MAX_TILES || t.rows() > MAX_TILES) return fail("window has too many tiles");

        if (t.paintable()) {
            if (t.w > MAX_TILESET_PX || t.h > MAX_TILESET_PX) return fail("tileset is too large");
            t.pixels.resize((size_t)t.w * t.h);
            rd.bytes(t.pixels.data(), t.pixels.size() * sizeof(SDL_Color));
            if (!rd.ok) return fail("file is truncated");
            if (!createTexture(r, t)) return fail("cannot create a texture");
            if (t.id > maxTileset) maxTileset = t.id;
        } else if (t.kind == Tileset::Kind::AnimationViewer) {
            if (t.w != t.tile || t.h != t.tile) return fail("animation viewer is not one tile");
            t.tilesetId = rd.i32();
            uint32_t frames = version >= 4 ? rd.u32() : 1;
            if (!rd.ok) return fail("file is truncated");
            if (frames < 1 || frames > (uint32_t)MAX_FRAMES) return fail("bad frame count");
            t.frames.assign(frames, Tileset::EMPTY_TILE);
            if (version >= 4)
                for (int& index : t.frames) {
                    index = rd.i32();
                    if (index < Tileset::EMPTY_TILE) return fail("bad tile index");
                }
            if (!rd.ok) return fail("file is truncated");
            t.dirty = false;
            if (t.id > maxViewer) maxViewer = t.id;
        } else {
            t.tilesetId = rd.i32();
            t.tiles.resize((size_t)t.tileCount());
            for (int& index : t.tiles) {
                index = rd.i32();
                if (index < Tileset::EMPTY_TILE) return fail("bad tile index");
            }
            if (!rd.ok) return fail("file is truncated");
            t.dirty = false;
            if (t.id > maxTileMap) maxTileMap = t.id;
        }
        loaded.push_back(std::move(t));
    }

    sets = std::move(loaded);
    nextTilesetId = maxTileset + 1;
    nextTileMapId = maxTileMap + 1;
    nextViewerId = maxViewer + 1;
    view = v;
    return true;
}
