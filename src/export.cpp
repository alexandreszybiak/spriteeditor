#include "export.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <utility>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "external/stb_image_write.h"
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

namespace fs = std::filesystem;

// `s` in upper case, to compare file names as Windows does (ASCII letters only).
static std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    return s;
}

// `name` made into a file name Windows accepts, without extension.
static std::string fileStem(std::string name) {
    for (char& c : name)
        if ((unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos) c = '_';
    while (!name.empty() && name.back() == ' ') name.pop_back();
    if (name.empty()) return "Tileset";
    // Device names are reserved, also with an extension.
    const std::string base = upper(name.substr(0, name.find('.')));
    const bool numbered = base.size() == 4 && base[3] >= '1' && base[3] <= '9' &&
                          (base.compare(0, 3, "COM") == 0 || base.compare(0, 3, "LPT") == 0);
    if (numbered || base == "CON" || base == "PRN" || base == "AUX" || base == "NUL")
        name.insert(0, "_");
    return name;
}

// Every tileset with the file it goes to. By id, not by layer order, so that reordering the
// layers never swaps the files of two tilesets with the same name.
static std::vector<std::pair<const Tileset*, fs::path>> exportFiles(const std::string& folder,
                                                                    const std::vector<Tileset>& sets) {
    std::vector<const Tileset*> order;
    for (const Tileset& t : sets)
        if (t.paintable()) order.push_back(&t);
    std::sort(order.begin(), order.end(), [](const Tileset* a, const Tileset* b) { return a->id < b->id; });

    std::vector<std::pair<const Tileset*, fs::path>> files;
    std::set<std::string> used;
    for (const Tileset* t : order) {
        const std::string stem = fileStem(t->name);
        std::string unique = stem;
        for (int n = 2; !used.insert(upper(unique)).second; ++n) unique = stem + " " + std::to_string(n);
        files.push_back({t, fs::u8path(folder) / fs::u8path(unique + ".png")});
    }
    return files;
}

// Written to a temporary file first, then moved over `file`, as for projects.
static bool writePng(const fs::path& file, const Tileset& t) {
    static_assert(sizeof(SDL_Color) == 4, "pixels are written as 4-byte RGBA");
    std::vector<char> png;
    auto append = [](void* out, void* data, int size) {
        const char* bytes = static_cast<const char*>(data);
        auto* buf = static_cast<std::vector<char>*>(out);
        buf->insert(buf->end(), bytes, bytes + size);
    };
    if (!stbi_write_png_to_func(append, &png, t.w, t.h, 4, t.pixels.data(), t.w * 4)) {
        std::fprintf(stderr, "Export failed: cannot encode %s\n", file.u8string().c_str());
        return false;
    }
    fs::path tmp = file;
    tmp += ".tmp";
    std::error_code ec;
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out.write(png.data(), (std::streamsize)png.size());
    out.close();
    if (!out) {
        std::fprintf(stderr, "Export failed: cannot write %s\n", tmp.u8string().c_str());
        fs::remove(tmp, ec);
        return false;
    }
    fs::rename(tmp, file, ec);  // replaces the previous export
    if (ec) {
        std::fprintf(stderr, "Export failed: cannot replace %s: %s\n", file.u8string().c_str(),
                     ec.message().c_str());
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

bool exportTilesets(const std::string& folder, const std::vector<Tileset>& sets) {
    bool ok = true;
    for (const auto& [t, file] : exportFiles(folder, sets)) ok = writePng(file, *t) && ok;
    return ok;
}

int countExisting(const std::string& folder, const std::vector<Tileset>& sets) {
    int n = 0;
    std::error_code ec;
    for (const auto& entry : exportFiles(folder, sets)) n += fs::exists(entry.second, ec);
    return n;
}
