#include "ui/Text.hpp"

#include <cstdio>
#include <string>

namespace ss {
namespace {
constexpr float kBase = 10.0f;
}

int textWidth(const char* text, int scale) {
    Vector2 m = MeasureTextEx(GetFontDefault(), text, kBase * static_cast<float>(scale), static_cast<float>(scale));
    return static_cast<int>(m.x);
}

void drawText(const char* text, int x, int y, int scale, Color color) {
    DrawTextEx(GetFontDefault(), text, {static_cast<float>(x), static_cast<float>(y)}, kBase * static_cast<float>(scale),
               static_cast<float>(scale), color);
}

void drawOutlined(const char* text, int x, int y, int scale, Color color, Color outline) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx != 0 || dy != 0) drawText(text, x + dx, y + dy, scale, outline);
    drawText(text, x, y, scale, color);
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
