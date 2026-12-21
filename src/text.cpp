#include "text.h"
#include "config.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "external/stb_truetype.h"
#pragma GCC diagnostic pop

namespace {

constexpr int FIRST = 32, LAST = 126, COUNT = LAST - FIRST + 1;  // printable ASCII
constexpr int ATLAS_W = 256;

struct GlyphInfo {
    SDL_Rect src;     // in the atlas
    int xoff, yoff;   // bitmap top-left relative to the pen on the baseline
    float advance;
};

SDL_Texture* atlas = nullptr;
GlyphInfo glyphs[COUNT];
float kern[COUNT][COUNT];  // extra advance between a pair of characters

bool printable(char c) { return c >= FIRST && c <= LAST; }

// The first of the UI fonts that loads, in Windows' font folder.
std::vector<unsigned char> loadFontFile() {
    const char* dir = SDL_getenv("WINDIR");
    std::string fonts = std::string(dir ? dir : "C:/Windows") + "/Fonts/";
    for (const char* name : {"segoeui.ttf", "tahoma.ttf", "arial.ttf"}) {
        size_t size = 0;
        void* data = SDL_LoadFile((fonts + name).c_str(), &size);
        if (!data) continue;
        std::vector<unsigned char> bytes((unsigned char*)data, (unsigned char*)data + size);
        SDL_free(data);
        return bytes;
    }
    return {};
}

}  // namespace

bool initText(SDL_Renderer* r) {
    std::vector<unsigned char> file = loadFontFile();
    stbtt_fontinfo font;
    if (file.empty() || !stbtt_InitFont(&font, file.data(), stbtt_GetFontOffsetForIndex(file.data(), 0))) {
        std::fprintf(stderr, "cannot load a UI font from the Windows font folder\n");
        return false;
    }

    // Scale the font so its capitals are TEXT_H pixels tall.
    int hx0, hy0, hx1, hy1;
    stbtt_GetCodepointBox(&font, 'H', &hx0, &hy0, &hx1, &hy1);
    const float scale = (float)TEXT_H / (float)hy1;

    // Lay the glyph bitmaps out in rows, then render them into one alpha bitmap.
    int penX = 1, penY = 1, rowH = 0;
    for (int i = 0; i < COUNT; ++i) {
        int x0, y0, x1, y1, adv, lsb;
        stbtt_GetCodepointBitmapBox(&font, FIRST + i, scale, scale, &x0, &y0, &x1, &y1);
        stbtt_GetCodepointHMetrics(&font, FIRST + i, &adv, &lsb);
        int w = x1 - x0, h = y1 - y0;
        if (penX + w + 1 > ATLAS_W) { penX = 1; penY += rowH + 1; rowH = 0; }
        glyphs[i] = GlyphInfo{{penX, penY, w, h}, x0, y0, adv * scale};
        penX += w + 1;
        rowH = SDL_max(rowH, h);
        for (int j = 0; j < COUNT; ++j)
            kern[i][j] = stbtt_GetCodepointKernAdvance(&font, FIRST + i, FIRST + j) * scale;
    }
    const int atlasH = penY + rowH + 1;
    std::vector<unsigned char> alpha((size_t)ATLAS_W * atlasH, 0);
    for (int i = 0; i < COUNT; ++i) {
        const SDL_Rect& s = glyphs[i].src;
        if (s.w > 0 && s.h > 0)
            stbtt_MakeCodepointBitmap(&font, &alpha[(size_t)s.y * ATLAS_W + s.x], s.w, s.h,
                                      ATLAS_W, scale, scale, FIRST + i);
    }

    // White pixels with the coverage as alpha: the draw color tints them.
    std::vector<Uint32> pixels(alpha.size());
    SDL_PixelFormat* fmt = SDL_AllocFormat(SDL_PIXELFORMAT_RGBA32);
    for (size_t i = 0; i < alpha.size(); ++i) pixels[i] = SDL_MapRGBA(fmt, 255, 255, 255, alpha[i]);
    SDL_FreeFormat(fmt);
    atlas = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, ATLAS_W, atlasH);
    if (!atlas) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_UpdateTexture(atlas, nullptr, pixels.data(), ATLAS_W * (int)sizeof(Uint32));
    SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND);
    return true;
}

void quitText() {
    if (atlas) SDL_DestroyTexture(atlas);
    atlas = nullptr;
}

int textWidth(const char* text) {
    float pen = 0;
    int prev = -1;
    for (; *text; ++text) {
        if (!printable(*text)) continue;
        int i = *text - FIRST;
        if (prev >= 0) pen += kern[prev][i];
        pen += glyphs[i].advance;
        prev = i;
    }
    return (int)std::ceil(pen);
}

void drawText(SDL_Renderer* r, const char* text, int x, int y) {
    if (!atlas) return;
    Uint8 cr, cg, cb, ca;
    SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
    SDL_SetTextureColorMod(atlas, cr, cg, cb);
    SDL_SetTextureAlphaMod(atlas, ca);
    const int baseline = y + TEXT_H;
    float pen = (float)x;
    int prev = -1;
    for (; *text; ++text) {
        if (!printable(*text)) continue;
        int i = *text - FIRST;
        if (prev >= 0) pen += kern[prev][i];
        const GlyphInfo& g = glyphs[i];
        if (g.src.w > 0) {
            SDL_Rect dst{(int)std::lround(pen) + g.xoff, baseline + g.yoff, g.src.w, g.src.h};
            SDL_RenderCopy(r, atlas, &g.src, &dst);
        }
        pen += g.advance;
        prev = i;
    }
}
