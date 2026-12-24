#include "ui/Menu.hpp"

#include <algorithm>
#include <cmath>

#include "core/Tuning.hpp"
#include "core/Input.hpp"
#include "ui/Text.hpp"

namespace ss {

Color ink(palette::Rgba c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * static_cast<float>(c.a))};
}

void drawControlBar(int x, int y, int w, Color c) {
    DrawRectangle(x, y, w, 1, c);
    DrawCircleLines(x - 3, y, 2.5f, c);
    DrawCircleLines(x + w + 3, y, 2.5f, c);
}

void drawSelectionThread(int x, int y, float sway, Color c) {
    // Hangs from the top edge like a puppet string, with a slight curve.
    constexpr int kSegments = 12;
    Vector2 prev{static_cast<float>(x) + sway, 0.0f};
    for (int i = 1; i <= kSegments; ++i) {
        float t = static_cast<float>(i) / kSegments;
        Vector2 p{static_cast<float>(x) + sway * (1.0f - t) * (1.0f - t), static_cast<float>(y - 4) * t};
        DrawLineV({std::round(prev.x), std::round(prev.y)}, {std::round(p.x), std::round(p.y)}, c);
        prev = p;
    }
    DrawCircleLines(x, y, 2.5f, c);
}

int drawMenuList(const std::vector<MenuItem>& items, int selected, int x, int y, int width, float sway, float alpha) {
    constexpr int kRow = 18;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const MenuItem& it = items[i];
        int ry = y + static_cast<int>(i) * kRow;
        bool on = static_cast<int>(i) == selected;
        Color text = !it.enabled ? ink(palette::Rule, alpha) : on ? ink(palette::Bone, alpha) : ink(palette::Ash, alpha * 0.85f);
        if (on) drawSelectionThread(x - 9, ry + 4, sway, ink(palette::Ember, alpha));
        drawOutlined(it.label.c_str(), x, ry, 1, text, ink(palette::Ink, alpha), FontRole::Hud);
        if (!it.value.empty()) {
            int vw = textWidth(it.value.c_str(), 1, FontRole::Hud);
            drawOutlined(it.value.c_str(), x + width - vw, ry, 1, on ? ink(palette::Ember, alpha) : ink(palette::Mist, alpha),
                         ink(palette::Ink, alpha), FontRole::Hud);
        }
    }
    return static_cast<int>(items.size()) * kRow;
}

const char* byDevice(const char* keys, const char* touch) { return touchUi() ? touch : keys; }

void drawHints(const char* text, float alpha) {
    int w = textWidth(text, 1);
    drawOutlined(text, tuning::kViewW - 12 - w, tuning::kViewH - 16, 1, ink(palette::Mist, alpha), ink(palette::Ink, alpha));
}

int stepSelection(const std::vector<MenuItem>& items, int selected, int dir) {
    if (items.empty()) return 0;
    int n = static_cast<int>(items.size());
    int s = selected;
    for (int i = 0; i < n; ++i) {
        s = (s + dir + n) % n;
        if (items[static_cast<std::size_t>(s)].enabled) return s;
    }
    return selected;
}

}  // namespace ss
