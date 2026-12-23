#include "world/CameraRig.hpp"

#include <cmath>

#include "core/Random.hpp"
#include "core/Tuning.hpp"
#include "entities/Player.hpp"

namespace ss {
namespace {

namespace cam = tuning::camera;
constexpr float kViewW = static_cast<float>(tuning::kViewW);
constexpr float kViewH = static_cast<float>(tuning::kViewH);
// Keep the hero a little below the middle: more sky than ground ahead.
constexpr float kFocusAboveFeet = 24.0f;
constexpr float kScreenBias = 22.0f;

// Smooth 1D noise in -1..1 with a fixed seed per axis.
float noise1(float t, std::uint32_t seed) {
    auto i = static_cast<int>(std::floor(t));
    float f = t - static_cast<float>(i);
    auto h = [seed](int n) { return static_cast<float>(hash2(n, 0, seed) & 0xFFFFu) / 32767.5f - 1.0f; };
    float s = f * f * (3.0f - 2.0f * f);
    return lerp(h(i), h(i + 1), s);
}

}  // namespace

Vec2 CameraRig::clampToRoom(Vec2 topLeft, const Rect& bounds) const {
    float maxX = std::max(bounds.left(), bounds.right() - kViewW);
    float maxY = std::max(bounds.top(), bounds.bottom() - kViewH);
    return {std::clamp(topLeft.x, bounds.left(), maxX), std::clamp(topLeft.y, bounds.top(), maxY)};
}

void CameraRig::reset(Vec2 feet, const Rect& bounds) {
    focus_ = {feet.x, feet.y - kFocusAboveFeet};
    look_ = lookDown_ = 0.0f;
    hint_ = {};
    fastFallTicks_ = 0;
    position_ = previous_ = clampToRoom({focus_.x - kViewW * 0.5f, focus_.y - kViewH * 0.5f + kScreenBias}, bounds);
}

void CameraRig::tick(const Player& hero, const Rect& bounds, float dt, Vec2 hint) {
    previous_ = position_;
    Vec2 p = hero.position();
    p.y -= kFocusAboveFeet;

    // Dead zone: the focus only moves when the hero leaves the box around it.
    float hw = cam::kDeadzoneW * 0.5f, hh = cam::kDeadzoneH * 0.5f;
    if (p.x > focus_.x + hw) focus_.x = p.x - hw;
    if (p.x < focus_.x - hw) focus_.x = p.x + hw;
    if (p.y > focus_.y + hh) focus_.y = p.y - hh;
    if (p.y < focus_.y - hh) focus_.y = p.y + hh;

    // Look-ahead eases toward the facing side with a 120 ms half-life.
    float lookTarget = sign(hero.facing) * cam::kLookahead;
    look_ = lerp(look_, lookTarget, smoothFactor(dt, cam::kLookaheadHalfLife));

    // Falling fast for 12 ticks pulls the view down to show the landing.
    fastFallTicks_ = hero.body.velocity.y > cam::kFallLookSpeed ? fastFallTicks_ + 1 : 0;
    float downTarget = fastFallTicks_ >= cam::kFallLookTicks ? cam::kFallLook : 0.0f;
    lookDown_ = lerp(lookDown_, downTarget, smoothFactor(dt, 0.10f));

    // Authored framing eases in and out over about a quarter second.
    hint_ = lerp(hint_, hint, smoothFactor(dt, 0.18f));

    Vec2 desired{focus_.x + look_ + hint_.x - kViewW * 0.5f, focus_.y + lookDown_ + hint_.y - kViewH * 0.5f + kScreenBias};
    desired = clampToRoom(desired, bounds);
    position_.x = desired.x;
    position_.y = lerp(position_.y, desired.y, smoothFactor(dt, 0.07f));

    // Trauma shake: 6 px x trauma^2, 25 Hz noise, decays 1.8 per second.
    time_ += dt;
    float amount = cam::kShakeMaxPx * trauma_ * trauma_;
    shake_ = {amount * noise1(time_ * cam::kShakeFrequency, 11u), amount * noise1(time_ * cam::kShakeFrequency, 23u)};
    trauma_ = std::max(0.0f, trauma_ - cam::kTraumaDecay * dt);
}

void CameraRig::addTrauma(float amount) { trauma_ = std::min(1.0f, trauma_ + amount); }

}  // namespace ss
