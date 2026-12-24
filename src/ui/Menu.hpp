#pragma once

#include <string>
#include <vector>

#include "core/Palette.hpp"
#include "raylib.h"

namespace ss {

// The menu language from docs/ART_DIRECTION.md 4.1: items in a left column,
// the chosen one marked by an ember thread dropping from the top edge with a
// small ring beside it (never a filled box), sections split by the control
// bar (a 1 px rule with a ring at each end). Corners stay sharp.

Color ink(palette::Rgba c, float a = 1.0f);

// The control bar.
void drawControlBar(int x, int y, int w, Color c);
// The selection thread: from the top of the screen down to `y`, ending in a
// ring just left of the item at (x, y). `sway` in px.
void drawSelectionThread(int x, int y, float sway, Color c);

struct MenuItem {
    std::string label;
    std::string value;   // right column, e.g. "50%"
    bool enabled = true;
};

// A vertical list. Returns the height used.
int drawMenuList(const std::vector<MenuItem>& items, int selected, int x, int y, int width, float sway, float alpha = 1.0f);

// A footer line of key hints, bottom right ("J pilih   K kembali").
void drawHints(const char* text, float alpha = 1.0f);
// The hint for the controls in use: keys, or the on-screen buttons.
const char* byDevice(const char* keys, const char* touch);

// Moves a selection with up/down edges, wrapping, skipping disabled items.
int stepSelection(const std::vector<MenuItem>& items, int selected, int dir);

}  // namespace ss
