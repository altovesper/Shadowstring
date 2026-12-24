#include "entities/Pickup.hpp"

#include <cmath>

#include "core/Palette.hpp"
#include "core/Settings.hpp"
#include "fx/Particles.hpp"
#include "raylib.h"

namespace ss {
namespace {

Color c(palette::Rgba p, float a = 1.0f) { return Color{p.r, p.g, p.b, static_cast<unsigned char>(255.0f * a)}; }

}  // namespace

Pickup::Pickup(const PickupRow& row, std::string spawnId, Vec2 feet)
    : Entity(Kind::Pickup), row_(row), spawnId_(std::move(spawnId)) {
    teleport(feet);
}

void Pickup::settle(TickContext& ctx) {
    time_ += ctx.dt;
    // A slow ember rising off it now and then, so it reads from afar.
    if (ctx.tick % 50 == 0) ctx.particles.mote(position_ + Vec2{ctx.rng.range(-5.0f, 5.0f), -14.0f}, ctx.rng);
}

float Pickup::glow() const { return 0.75f + 0.25f * std::sin(time_ * 2.4f); }

void Pickup::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    int x = static_cast<int>(roundPx(at.x));
    int y = static_cast<int>(roundPx(at.y));
    if (row_.kind == PickupKind::Shards) {
        // A tied cloth pouch on the ground, a Keping peeking out of the neck.
        DrawRectangle(x - 6, y - 2, 13, 2, c(palette::Ink, 0.6f));
        DrawRectangle(x - 5, y - 9, 11, 7, c(palette::BoneShade));
        DrawRectangle(x - 4, y - 10, 9, 1, c(palette::BoneShade));
        DrawRectangle(x - 5, y - 4, 11, 2, Color{0x7E, 0x72, 0x60, 255});
        DrawRectangle(x - 2, y - 12, 5, 2, c(palette::Rule));
        DrawRectangle(x - 1, y - 14, 3, 2, c(palette::BoneShade));
        DrawRectangle(x + 2, y - 15, 3, 3, c(palette::Coin));
        if (std::fmod(time_, 2.2f) < 0.12f) DrawRectangle(x + 3, y - 16, 1, 1, c(palette::Lamp));
        return;
    }
    // A charm hanging off a short snag of thread, swaying a little.
    float bob = rc.settings.reducedMotion ? 0.0f : std::sin(time_ * 1.8f) * 1.5f;
    int by = y - 16 + static_cast<int>(std::lround(bob));
    DrawLine(x, by - 10, x, by - 3, c(palette::Ash, 0.8f));
    DrawRectangle(x - 3, by - 3, 7, 7, c(palette::Rule));
    DrawRectangle(x - 2, by - 2, 5, 5, c(palette::EmberDeep));
    DrawRectangle(x - 1, by - 1, 3, 3, c(palette::Ember));
    DrawRectangle(x, by - 1, 1, 1, c(palette::Lamp));
    DrawRectangle(x - 4, by + 1, 1, 1, c(palette::BoneShade));
    DrawRectangle(x + 4, by + 1, 1, 1, c(palette::BoneShade));
}

void Stall::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    int x = static_cast<int>(roundPx(at.x));
    int y = static_cast<int>(roundPx(at.y));
    const Color wood{0x3C, 0x26, 0x22, 255}, woodHi{0x5C, 0x3A, 0x2A, 255}, cloth{0x8A, 0x5A, 0x36, 255};
    const Color clothShade{0x5C, 0x3A, 0x2A, 255}, ink = c(palette::Ink);
    // Posts.
    DrawRectangle(x - 28, y - 44, 3, 44, wood);
    DrawRectangle(x + 25, y - 44, 3, 44, wood);
    // Awning: a sagging strip of cloth with a scalloped hem.
    for (int i = 0; i < 60; ++i) {
        int sag = static_cast<int>(std::lround(std::sin(static_cast<float>(i) / 59.0f * 3.14159f) * 3.0f));
        DrawRectangle(x - 30 + i, y - 50 + sag, 1, 7, (i / 10) % 2 == 0 ? cloth : clothShade);
        if (i % 10 < 7) DrawRectangle(x - 30 + i, y - 43 + sag, 1, 1, (i / 10) % 2 == 0 ? cloth : clothShade);
    }
    DrawRectangle(x - 31, y - 51, 62, 1, ink);
    // Counter with a lighter top edge.
    DrawRectangle(x - 26, y - 18, 52, 18, wood);
    DrawRectangle(x - 26, y - 19, 52, 2, woodHi);
    for (int i = -20; i < 26; i += 9) DrawRectangle(x + i, y - 16, 1, 15, ink);
    // Honesty box: a little chest with a coin slot.
    DrawRectangle(x - 20, y - 26, 12, 7, woodHi);
    DrawRectangle(x - 20, y - 26, 12, 1, c(palette::BoneShade));
    DrawRectangle(x - 16, y - 24, 4, 1, ink);
    // The map: a tied roll, gone once bought.
    if (!sold_) {
        DrawRectangle(x - 2, y - 24, 16, 5, c(palette::Bone));
        DrawRectangle(x - 2, y - 24, 2, 5, c(palette::BoneShade));
        DrawRectangle(x + 12, y - 24, 2, 5, c(palette::BoneShade));
        DrawRectangle(x + 5, y - 24, 1, 5, c(palette::EmberDeep));
    }
    // A wooden tag hanging under the awning, and the lantern.
    DrawLine(x - 6, y - 44, x - 6, y - 38, ink);
    DrawRectangle(x - 12, y - 38, 13, 7, woodHi);
    DrawRectangle(x - 10, y - 36, 9, 1, c(palette::BoneShade, 0.7f));
    DrawRectangle(x - 10, y - 34, 6, 1, c(palette::BoneShade, 0.7f));
    Vec2 l = lantern() - rc.origin;
    int lx = static_cast<int>(roundPx(l.x)), ly = static_cast<int>(roundPx(l.y));
    DrawLine(lx, ly - 6, lx, ly - 3, ink);
    DrawRectangle(lx - 2, ly - 3, 5, 6, ink);
    float f = 0.85f + 0.15f * std::sin(time_ * 9.0f);
    DrawRectangle(lx - 1, ly - 2, 3, 4, c(palette::Lamp, f));
}

}  // namespace ss
