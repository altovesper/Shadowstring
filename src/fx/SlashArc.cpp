#include "fx/SlashArc.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "core/Palette.hpp"
#include "raylib.h"
#include "rlgl.h"

namespace ss {
namespace {

constexpr int kSegments = 18;
constexpr float kPi = 3.14159265f;

float easeOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t); }

void band(const SlashArcShape& s, Vec2 c, float dir, float tailDeg, float headDeg, float inner, float outer,
          palette::Rgba color, float alpha) {
    rlBegin(RL_TRIANGLES);
    auto a = static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    rlColor4ub(color.r, color.g, color.b, a);
    auto point = [&](float deg, float r) {
        float t = deg * kPi / 180.0f;
        return Vec2{c.x + dir * std::cos(t) * (s.radiusX + r), c.y + std::sin(t) * (s.radiusY + r)};
    };
    for (int i = 0; i < kSegments; ++i) {
        float u0 = static_cast<float>(i) / kSegments, u1 = static_cast<float>(i + 1) / kSegments;
        // Thin at the tail, full just behind the head, a sharp point at the head.
        auto width = [](float u) { return std::pow(std::sin(kPi * std::min(u * 0.92f + 0.04f, 1.0f)), 0.6f) * (0.25f + 0.75f * u); };
        float w0 = width(u0), w1 = width(u1);
        float d0 = lerp(tailDeg, headDeg, u0), d1 = lerp(tailDeg, headDeg, u1);
        Vec2 o0 = point(d0, outer * w0), i0 = point(d0, -inner * w0);
        Vec2 o1 = point(d1, outer * w1), i1 = point(d1, -inner * w1);
        // Both windings so the strip shows whichever way the sweep turns.
        for (auto [p, q, r] : {std::tuple{o0, i0, o1}, std::tuple{i0, i1, o1}, std::tuple{o0, o1, i0}, std::tuple{i0, o1, i1}}) {
            rlVertex2f(p.x, p.y);
            rlVertex2f(q.x, q.y);
            rlVertex2f(r.x, r.y);
        }
    }
    rlEnd();
}

}  // namespace

void drawSlashArc(const SlashArcShape& s, Vec2 feet, Facing facing, float swingTick, bool reducedMotion) {
    if (swingTick < 0.0f || swingTick >= static_cast<float>(kSlashArcTicks)) return;
    float dir = sign(facing);
    Vec2 c{feet.x + dir * s.center.x, feet.y + s.center.y};
    // The head runs the whole sweep in three ticks; the tail chases it and
    // the trail is gone three ticks later.
    float head = easeOut(std::clamp((swingTick + 1.0f) / 3.0f, 0.0f, 1.0f));
    float tail = std::clamp((swingTick - 1.0f) / 4.0f, 0.0f, 1.0f);
    tail = tail * tail * 0.95f;
    float headDeg = lerp(s.fromDeg, s.toDeg, head);
    float tailDeg = lerp(s.fromDeg, s.toDeg, tail);
    float fade = 1.0f - std::clamp((swingTick - 2.0f) / 4.0f, 0.0f, 1.0f);
    if (reducedMotion) fade *= 0.7f;

    rlDrawRenderBatchActive();
    BeginBlendMode(BLEND_ADDITIVE);
    band(s, c, dir, tailDeg, headDeg, s.width * 0.9f, 1.2f, palette::EmberDeep, fade);
    band(s, c, dir, tailDeg, headDeg, s.width * 0.7f, 0.6f, palette::Ember, fade * 0.85f);
    band(s, c, dir, tailDeg, headDeg, s.width * 0.35f, 0.0f, palette::Lamp, fade);
    rlDrawRenderBatchActive();
    EndBlendMode();
}

}  // namespace ss
