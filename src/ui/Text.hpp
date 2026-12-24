#pragma once

#include "raylib.h"

namespace ss {

// Pixel text on the internal 480x270 canvas, using raylib's built-in
// 10 px bitmap font at whole multiples so glyphs stay crisp.
int textWidth(const char* text, int scale);
void drawText(const char* text, int x, int y, int scale, Color color);
void drawOutlined(const char* text, int x, int y, int scale, Color color, Color outline);
// 1204 -> "1.204" (Indonesian grouping).
const char* formatThousands(int value);

}  // namespace ss
