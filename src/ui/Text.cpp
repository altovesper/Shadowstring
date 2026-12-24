#include "ui/Text.hpp"

#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <string>

// raylib compiles stb_truetype as static functions inside rtext.c, so this
// file includes its own copy to rasterise faces on the pixel grid.
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include "external/stb_truetype.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace ss {
namespace {

struct Face {
    const char* file;      // under the data root; empty = built-in font
    int basePx;            // internal pixels at scale 1
    int spacing;           // extra pixels between glyphs at scale 1
    std::array<int, 3> sizes;  // rasterised natively; other scales enlarge the base atlas
    int threshold;         // 0 keeps antialiasing; otherwise coverage cut-off (0..255)
    bool emSized;          // sizes are em pixels (pixel fonts) rather than full height
    bool keepHairlines;    // small sizes keep thin strokes a flat cut would drop
};

// The single swap point for typefaces (docs/ART_DIRECTION.md section 3).
// Every face is rasterised at the exact pixel sizes the 480x270 view draws
// it at, and its coverage is cut to on/off so glyphs land on whole pixels
// and stay sharp after the integer upscale, like the rest of the art.
const std::array<Face, 3> kFaces{{
    // Display: Cinzel capitals (variable file; stb_truetype loads its 400 instance).
    {"assets/fonts/cinzel/Cinzel[wght].ttf", 12, 1, {12, 24, 48}, 96, false, true},
    // Body: IM Fell English for sentences.
    {"assets/fonts/im-fell-english/IMFeENrm28P.ttf", 16, 0, {16, 32, 0}, 100, false, false},
    // Hud: Silkscreen, drawn only at multiples of its 8 px grid.
    {"assets/fonts/silkscreen/Silkscreen-Regular.ttf", 8, 0, {8, 16, 0}, 128, true, false},
}};

struct Atlas {
    Font font{};
    int px = 0;
};

struct Loaded {
    std::array<Atlas, 3> atlases{};
    bool custom = false;
    int basePx = 10;
    int spacing = 1;
};
std::array<Loaded, 3> g_fonts{};

const Loaded& face(FontRole role) { return g_fonts[static_cast<std::size_t>(role)]; }

// The atlas that draws `px` pixels tall, and the size to ask raylib for.
struct Pick {
    Font font;
    float size;
    float spacing;
};

Pick pick(FontRole role, int scale) {
    const Loaded& l = face(role);
    int px = l.basePx * scale;
    auto s = static_cast<float>(scale);
    if (!l.custom) return {GetFontDefault(), static_cast<float>(px), static_cast<float>(l.spacing) * s};
    for (const Atlas& a : l.atlases)
        if (a.px > 0 && a.px == px) return {a.font, static_cast<float>(px), static_cast<float>(l.spacing) * s};
    return {l.atlases[0].font, static_cast<float>(px), static_cast<float>(l.spacing) * s};
}

Font rasterise(const unsigned char* data, int px, bool emSized, int threshold, bool keepHairlines) {
    stbtt_fontinfo info;
    if (stbtt_InitFont(&info, data, stbtt_GetFontOffsetForIndex(data, 0)) == 0) return Font{};
    // Pixel fonts are drawn on their em grid (Silkscreen: 8 px per em), so
    // their squares stay squares; outline faces are sized by full height.
    float scale = emSized ? stbtt_ScaleForMappingEmToPixels(&info, static_cast<float>(px))
                          : stbtt_ScaleForPixelHeight(&info, static_cast<float>(px));
    int ascent = 0, descent = 0, gap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    // ASCII plus the middle dot and em dash used in notices.
    std::array<int, 97> codepoints{};
    int n = 0;
    for (int c = 32; c < 127; ++c) codepoints[static_cast<std::size_t>(n++)] = c;
    codepoints[static_cast<std::size_t>(n++)] = 0x00B7;
    codepoints[static_cast<std::size_t>(n++)] = 0x2014;
    Font f{};
    f.baseSize = px;
    f.glyphCount = n;
    f.glyphPadding = 1;
    f.glyphs = static_cast<GlyphInfo*>(MemAlloc(static_cast<unsigned int>(n * static_cast<int>(sizeof(GlyphInfo)))));
    for (int i = 0; i < n; ++i) {
        GlyphInfo& g = f.glyphs[i];
        int cp = codepoints[static_cast<std::size_t>(i)];
        g.value = cp;
        int advance = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&info, cp, &advance, &lsb);
        g.advanceX = static_cast<int>(std::lround(static_cast<float>(advance) * scale));
        int w = 0, h = 0, xo = 0, yo = 0;
        unsigned char* bits = cp == ' ' ? nullptr : stbtt_GetCodepointBitmap(&info, scale, scale, cp, &w, &h, &xo, &yo);
        g.offsetX = xo;
        g.offsetY = yo + static_cast<int>(std::lround(static_cast<float>(ascent) * scale));
        if (bits == nullptr || w <= 0 || h <= 0) {
            // raylib's atlas wants an image for every glyph; a blank one will do.
            w = std::max(1, g.advanceX);
            h = 1;
            g.image = GenImageColor(w, h, BLANK);
            ImageFormat(&g.image, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
            if (bits != nullptr) stbtt_FreeBitmap(bits, nullptr);
            continue;
        }
        if (threshold > 0) {
            // At small sizes a hairline (Cinzel's E bar, the spine of an S)
            // spreads over two rows at half coverage and a flat cut drops it.
            // Keep the stronger pixel of such a pair: a ridge in either axis.
            std::vector<unsigned char> keep(static_cast<std::size_t>(w * h), 0);
            auto at = [&](int x, int y) -> int {
                return x < 0 || y < 0 || x >= w || y >= h ? 0 : bits[y * w + x];
            };
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    int c = at(x, y);
                    bool on = c >= threshold;
                    if (!on && keepHairlines && px < 20 && c >= 40) {
                        // A ridge stands clearly above both neighbours on one
                        // axis; the soft edge of a thick stem does not.
                        auto ridge = [&](int a, int b) {
                            return c >= a && c >= b && a < threshold && b < threshold && c - std::min(a, b) >= 24;
                        };
                        on = ridge(at(x, y - 1), at(x, y + 1)) || ridge(at(x - 1, y), at(x + 1, y));
                    }
                    keep[static_cast<std::size_t>(y * w + x)] = on ? 255 : 0;
                }
            std::memcpy(bits, keep.data(), keep.size());
        }
        Image img{};
        img.width = w;
        img.height = h;
        img.mipmaps = 1;
        img.format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE;
        img.data = MemAlloc(static_cast<unsigned int>(w * h));
        std::memcpy(img.data, bits, static_cast<std::size_t>(w * h));
        stbtt_FreeBitmap(bits, nullptr);
        g.image = img;
    }
    Image atlas = GenImageFontAtlas(f.glyphs, &f.recs, n, px, f.glyphPadding, 0);
    f.texture = LoadTextureFromImage(atlas);
    UnloadImage(atlas);
    SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
    return f;
}

}  // namespace

void loadFonts(const std::string& dataRoot) {
    for (std::size_t i = 0; i < kFaces.size(); ++i) {
        Loaded& l = g_fonts[i];
        l = Loaded{};
        const Face& f = kFaces[i];
        std::string path = dataRoot + f.file;
        if (!FileExists(path.c_str())) continue;
        int bytes = 0;
        unsigned char* data = LoadFileData(path.c_str(), &bytes);
        if (data == nullptr) continue;
        bool ok = true;
        for (std::size_t k = 0; k < f.sizes.size(); ++k) {
            if (f.sizes[k] <= 0) continue;
            l.atlases[k].font = rasterise(data, f.sizes[k], f.emSized, f.threshold, f.keepHairlines);
            l.atlases[k].px = f.sizes[k];
            ok = ok && l.atlases[k].font.texture.id != 0;
        }
        UnloadFileData(data);
        if (!ok) {
            for (Atlas& a : l.atlases)
                if (a.font.texture.id != 0) UnloadFont(a.font);
            l = Loaded{};
            continue;
        }
        l.custom = true;
        l.basePx = f.basePx;
        l.spacing = f.spacing;
    }
}

void unloadFonts() {
    for (Loaded& l : g_fonts) {
        if (l.custom)
            for (Atlas& a : l.atlases)
                if (a.px > 0) UnloadFont(a.font);
        l = Loaded{};
    }
}

bool fontsLoaded() { return g_fonts[0].custom && g_fonts[1].custom && g_fonts[2].custom; }

int textWidth(const char* text, int scale, FontRole role) {
    Pick p = pick(role, scale);
    return static_cast<int>(MeasureTextEx(p.font, text, p.size, p.spacing).x);
}

int textHeight(int scale, FontRole role) { return face(role).basePx * scale; }

void drawText(const char* text, int x, int y, int scale, Color color, FontRole role) {
    Pick p = pick(role, scale);
    DrawTextEx(p.font, text, {static_cast<float>(x), static_cast<float>(y)}, p.size, p.spacing, color);
}

void drawOutlined(const char* text, int x, int y, int scale, Color color, Color outline, FontRole role) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx != 0 || dy != 0) drawText(text, x + dx, y + dy, scale, outline, role);
    drawText(text, x, y, scale, color, role);
}

int spacedWidth(const char* text, int scale, int extra, FontRole role) {
    Pick p = pick(role, scale);
    return static_cast<int>(MeasureTextEx(p.font, text, p.size, p.spacing + static_cast<float>(extra)).x);
}

void drawSpaced(const char* text, int x, int y, int scale, int extra, Color color, FontRole role) {
    Pick p = pick(role, scale);
    Vector2 at{static_cast<float>(x), static_cast<float>(y)};
    DrawTextEx(p.font, text, at, p.size, p.spacing + static_cast<float>(extra), color);
    // Cinzel ships as a variable font and loads at its 400 weight; one
    // pixel of overdraw gives display lines the 600 weight the art asks for.
    if (role == FontRole::Display && scale >= 2) DrawTextEx(p.font, text, {at.x + 1.0f, at.y}, p.size, p.spacing + static_cast<float>(extra), color);
}

const char* formatThousands(int value) {
    static char buffer[32];
    std::string digits = std::to_string(value < 0 ? -value : value);
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.insert(out.begin(), '.');
        out.insert(out.begin(), *it);
        ++count;
    }
    if (value < 0) out.insert(out.begin(), '-');
    std::snprintf(buffer, sizeof buffer, "%s", out.c_str());
    return buffer;
}

}  // namespace ss
