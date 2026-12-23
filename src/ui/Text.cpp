#include "ui/Text.hpp"

#include <array>
#include <cstdio>
#include <string>

namespace ss {
namespace {

struct Face {
    const char* file;   // under the data root; empty = built-in font
    int pixelSize;      // the size the face is rasterised at, in internal pixels
    int spacing;
};

// The single swap point for typefaces. Files are OFL and not in the repo
// yet; until they are, every role falls back to raylib's bitmap font.
constexpr std::array<Face, 3> kFaces{{
    {"assets/fonts/Cinzel-SemiBold.ttf", 16, 1},    // Display
    {"assets/fonts/IMFellEnglish-Regular.ttf", 16, 0},  // Body
    {"assets/fonts/Silkscreen-Regular.ttf", 8, 1},  // Hud
}};

struct Loaded {
    Font font{};
    bool custom = false;
    float size = 10.0f;
    float spacing = 1.0f;
};
std::array<Loaded, 3> g_fonts{};

const Loaded& face(FontRole role) {
    const Loaded& l = g_fonts[static_cast<std::size_t>(role)];
    return l;
}

Font fontOf(const Loaded& l) { return l.custom ? l.font : GetFontDefault(); }

}  // namespace

void loadFonts(const std::string& dataRoot) {
    for (std::size_t i = 0; i < kFaces.size(); ++i) {
        Loaded& l = g_fonts[i];
        l = Loaded{};
        std::string path = dataRoot + kFaces[i].file;
        if (FileExists(path.c_str())) {
            l.font = LoadFontEx(path.c_str(), kFaces[i].pixelSize, nullptr, 0);
            if (l.font.texture.id != 0) {
                SetTextureFilter(l.font.texture, TEXTURE_FILTER_POINT);
                l.custom = true;
                l.size = static_cast<float>(kFaces[i].pixelSize);
                l.spacing = static_cast<float>(kFaces[i].spacing);
            }
        }
    }
}

void unloadFonts() {
    for (Loaded& l : g_fonts) {
        if (l.custom) UnloadFont(l.font);
        l = Loaded{};
    }
}

int textWidth(const char* text, int scale, FontRole role) {
    const Loaded& l = face(role);
    auto s = static_cast<float>(scale);
    Vector2 m = MeasureTextEx(fontOf(l), text, l.size * s, l.spacing * s);
    return static_cast<int>(m.x);
}

int textHeight(int scale, FontRole role) { return static_cast<int>(face(role).size) * scale; }

void drawText(const char* text, int x, int y, int scale, Color color, FontRole role) {
    const Loaded& l = face(role);
    auto s = static_cast<float>(scale);
    DrawTextEx(fontOf(l), text, {static_cast<float>(x), static_cast<float>(y)}, l.size * s, l.spacing * s, color);
}

void drawOutlined(const char* text, int x, int y, int scale, Color color, Color outline, FontRole role) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx != 0 || dy != 0) drawText(text, x + dx, y + dy, scale, outline, role);
    drawText(text, x, y, scale, color, role);
}

int spacedWidth(const char* text, int scale, int extra, FontRole role) {
    const Loaded& l = face(role);
    auto s = static_cast<float>(scale);
    Vector2 m = MeasureTextEx(fontOf(l), text, l.size * s, l.spacing * s + static_cast<float>(extra));
    return static_cast<int>(m.x);
}

void drawSpaced(const char* text, int x, int y, int scale, int extra, Color color, FontRole role) {
    const Loaded& l = face(role);
    auto s = static_cast<float>(scale);
    DrawTextEx(fontOf(l), text, {static_cast<float>(x), static_cast<float>(y)}, l.size * s,
               l.spacing * s + static_cast<float>(extra), color);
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
