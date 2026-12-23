#pragma once

#include <algorithm>
#include <cmath>

namespace ss {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    constexpr bool operator==(const Vec2&) const = default;
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr float left() const { return x; }
    constexpr float right() const { return x + w; }
    constexpr float top() const { return y; }
    constexpr float bottom() const { return y + h; }
    constexpr Vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    constexpr Rect translated(Vec2 d) const { return {x + d.x, y + d.y, w, h}; }
    constexpr bool overlaps(const Rect& o) const {
        return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h;
    }
    constexpr bool contains(Vec2 p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
    constexpr bool operator==(const Rect&) const = default;
};

enum class Facing : signed char { Left = -1, Right = 1 };

constexpr float sign(Facing f) { return static_cast<float>(static_cast<signed char>(f)); }

// A box authored for an actor facing right, mirrored around the origin when it faces left.
constexpr Rect orient(const Rect& local, Facing facing) {
    if (facing == Facing::Right) return local;
    return {-local.x - local.w, local.y, local.w, local.h};
}

inline float approach(float value, float target, float delta) {
    if (value < target) return std::min(value + delta, target);
    return std::max(value - delta, target);
}

constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }
constexpr Vec2 lerp(Vec2 a, Vec2 b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t)}; }

// Frame-rate independent exponential smoothing expressed as a half-life.
inline float smoothFactor(float dt, float halfLife) {
    if (halfLife <= 0.0f) return 1.0f;
    return 1.0f - std::exp2(-dt / halfLife);
}

inline float roundPx(float v) { return std::floor(v + 0.5f); }

}  // namespace ss
