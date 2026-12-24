#include "entities/Campfire.hpp"

#include <cmath>

#include "core/Palette.hpp"
#include "core/Random.hpp"
#include "fx/Particles.hpp"
#include "raylib.h"

namespace ss {

void Campfire::settle(TickContext& ctx) {
    phase_ += ctx.dt;
    // About +-6% at 7 to 11 Hz, two detuned waves (docs/ART_DIRECTION.md 6.4).
    flicker_ = 1.0f + 0.035f * std::sin(phase_ * 6.28f * 7.3f) + 0.025f * std::sin(phase_ * 6.28f * 10.7f + 1.3f);
    if (stoked_) flicker_ *= 1.25f;
    if (ctx.tick % (stoked_ ? 1u : 2u) == 0) ctx.particles.flame(position_ + Vec2{0.0f, -4.0f}, ctx.rng);
}

void Campfire::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    drawLogs(static_cast<int>(roundPx(at.x)), static_cast<int>(roundPx(at.y)));
}

void Campfire::drawLogs(int x, int y) {
    auto c = [](palette::Rgba p) { return Color{p.r, p.g, p.b, p.a}; };
    // Stones and crossed logs, a few pixels each.
    DrawRectangle(x - 11, y - 3, 22, 3, c(palette::Night2));
    DrawRectangle(x - 9, y - 4, 4, 2, c(palette::Rule));
    DrawRectangle(x + 5, y - 4, 4, 2, c(palette::Rule));
    DrawRectangle(x - 8, y - 6, 16, 2, c(palette::EmberDeep));
    DrawRectangle(x - 6, y - 8, 12, 2, Color{0x4A, 0x22, 0x14, 255});
    DrawRectangle(x - 3, y - 7, 6, 3, c(palette::Ember));
    DrawRectangle(x - 1, y - 9, 2, 2, c(palette::Lamp));
}

}  // namespace ss
