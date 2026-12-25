#pragma once

#include "core/Math.hpp"

namespace ss {

// The blade's trail, drawn in code instead of the flat crescent baked into
// the Hero Knight sheets: a thin, tapered sweep that lives for the first few
// ticks of the active window, bright core with an ember edge, added on top
// of the scene so it reads as speed rather than as a shape.
struct SlashArcShape {
    float fromDeg = -110.0f;  // where the sweep starts (0 = straight ahead, -90 = up)
    float toDeg = 40.0f;      // where it ends
    float radiusX = 30.0f;
    float radiusY = 24.0f;
    Vec2 center{2.0f, -22.0f};  // relative to the feet, facing right
    float width = 3.5f;         // widest point of the core, in internal pixels
};

namespace slash_shapes {
inline constexpr SlashArcShape kSlash{};
inline constexpr SlashArcShape kCombo{40.0f, -105.0f, 34.0f, 22.0f, {0.0f, -24.0f}, 4.0f};
inline constexpr SlashArcShape kAir{-100.0f, 55.0f, 28.0f, 26.0f, {2.0f, -24.0f}, 3.5f};
// Third ground hit: a flat ring that goes all the way round the hero.
inline constexpr SlashArcShape kSpin{-200.0f, 160.0f, 40.0f, 13.0f, {0.0f, -20.0f}, 4.5f};
// Over the head, from behind to in front.
inline constexpr SlashArcShape kUp{-175.0f, -5.0f, 26.0f, 30.0f, {0.0f, -30.0f}, 4.0f};
// Under the feet, in front to behind.
inline constexpr SlashArcShape kDown{5.0f, 175.0f, 24.0f, 26.0f, {0.0f, -14.0f}, 4.0f};
}  // namespace slash_shapes

// Ticks the trail stays on screen, counted from the first active tick.
inline constexpr int kSlashArcTicks = 6;

// `swingTick` is 0 on the first active tick. Draws nothing outside the window.
void drawSlashArc(const SlashArcShape& shape, Vec2 feetOnScreen, Facing facing, float swingTick, bool reducedMotion);

}  // namespace ss
