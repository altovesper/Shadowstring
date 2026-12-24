#include "entities/Shade.hpp"

#include <cmath>

#include "core/Palette.hpp"
#include "fx/Particles.hpp"
#include "raylib.h"
#include "render/SpriteShader.hpp"

namespace ss {
namespace {

Color col(palette::Rgba c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

}  // namespace

Shade::Shade(Vec2 feet, int shards, const AnimSet* heroAnims) : Entity(Kind::Shade), shards_(shards) {
    teleport(feet);
    animator_.setSet(heroAnims);
    animator_.play(AnimId::Idle);
}

void Shade::settle(TickContext& ctx) {
    time_ += ctx.dt;
    animator_.advance();
    // A Keping glint now and then, so the shade reads as "something to fetch".
    if (ctx.tick % 40 == 0) ctx.particles.mote(position_ + Vec2{ctx.rng.range(-6.0f, 6.0f), -20.0f}, ctx.rng);
}

void Shade::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    float breathe = 0.5f + 0.5f * std::sin(time_ * 2.4f);
    // The hero's own silhouette in ink, edged faintly with coin light.
    rc.shader.apply({.mix = 1.0f, .mixColor = palette::Coin});
    animator_.draw(at + Vec2{-1.0f, 0.0f}, Facing::Left, static_cast<std::uint8_t>(60.0f + 50.0f * breathe));
    animator_.draw(at + Vec2{1.0f, 0.0f}, Facing::Left, static_cast<std::uint8_t>(60.0f + 50.0f * breathe));
    rc.shader.apply({.mix = 1.0f, .mixColor = palette::Ink});
    animator_.draw(at, Facing::Left, 215);
    rc.shader.reset();
    // The Keping it holds.
    int x = static_cast<int>(roundPx(at.x)) - 4, y = static_cast<int>(roundPx(at.y - 24.0f + 1.5f * std::sin(time_ * 3.0f)));
    DrawRectangle(x, y, 2, 2, col(palette::Coin, 0.9f));
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircle(x + 1, y + 1, 5.0f, col(palette::Coin, 0.18f + 0.1f * breathe));
    EndBlendMode();
}

void AbilityReward::settle(TickContext& ctx) {
    time_ += ctx.dt;
    ++age_;
    if (ctx.tick % 6 == 0) ctx.particles.flame(position_ + Vec2{ctx.rng.range(-4.0f, 4.0f), -12.0f}, ctx.rng);
}

void AbilityReward::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    float bob = std::round(2.0f * std::sin(time_ * 2.2f));
    float appear = std::clamp(static_cast<float>(age_) / 40.0f, 0.0f, 1.0f);
    int cx = static_cast<int>(roundPx(at.x)), cy = static_cast<int>(roundPx(at.y - 16.0f + bob));
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircle(cx, cy, 16.0f * appear, col(palette::Ember, 0.16f));
    DrawCircle(cx, cy, 7.0f * appear, col(palette::Lamp, 0.25f));
    EndBlendMode();
    // A diamond Keping, ember edge and lamp core: the shape the HUD uses for health.
    float r = 6.0f * appear;
    Vector2 top{static_cast<float>(cx), cy - r - 2.0f}, right{cx + r, static_cast<float>(cy)}, bottom{static_cast<float>(cx), cy + r + 2.0f},
        left{cx - r, static_cast<float>(cy)};
    DrawTriangle(top, left, bottom, col(palette::EmberDeep, appear));
    DrawTriangle(top, bottom, right, col(palette::Ember, appear));
    DrawTriangle({static_cast<float>(cx), cy - r + 1.0f}, {cx - r * 0.45f, static_cast<float>(cy)}, {static_cast<float>(cx), cy + r * 0.4f},
                 col(palette::Lamp, appear));
}

}  // namespace ss
