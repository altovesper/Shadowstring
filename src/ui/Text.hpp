#pragma once

#include <string>

#include "raylib.h"

namespace ss {

// The three text voices from docs/ART_DIRECTION.md section 3. Every piece
// of text names its role; the face behind a role is chosen in one place
// (Text.cpp, `kFaces`), so Cinzel and Silkscreen drop in by adding their
// OFL files without touching a single call site.
enum class FontRole : unsigned char { Display, Body, Hud };

// Loads the role faces whose files exist under `dataRoot`; roles without a
// file keep raylib's built-in 10 px bitmap font.
// Roles: Display = Cinzel (titles, area and boss names), Body = IM Fell
// English (sentences), Hud = Silkscreen (HUD, labels, menus, key hints). Safe to call once after
// the window opens; call unloadFonts() before it closes.
void loadFonts(const std::string& dataRoot);
void unloadFonts();
bool fontsLoaded();

// `scale` is a whole multiple of the face's pixel size, so glyphs stay on
// the 480x270 pixel grid and never blur.
int textWidth(const char* text, int scale, FontRole role = FontRole::Hud);
int textHeight(int scale, FontRole role = FontRole::Hud);
void drawText(const char* text, int x, int y, int scale, Color color, FontRole role = FontRole::Hud);
void drawOutlined(const char* text, int x, int y, int scale, Color color, Color outline, FontRole role = FontRole::Hud);
// Letter-spaced capitals for display lines (area and boss names).
void drawSpaced(const char* text, int x, int y, int scale, int extraSpacing, Color color, FontRole role = FontRole::Display);
int spacedWidth(const char* text, int scale, int extraSpacing, FontRole role = FontRole::Display);
// 1204 -> "1.204" (Indonesian grouping).
const char* formatThousands(int value);

}  // namespace ss
