#pragma once

#include "core/Math.hpp"

namespace ss {

class Player;

// Follows the hero with a dead zone, a smoothed look-ahead in the facing
// direction and a look-down while falling fast, clamped to the room.
// Screen shake uses the trauma model: offset grows with trauma squared.
class CameraRig {
public:
    void reset(Vec2 feet, const Rect& bounds);
    // `hint`: the authored look offset for where the hero stands (eased).
    void tick(const Player& hero, const Rect& bounds, float dt, Vec2 hint = {});
    Vec2 hint() const { return hint_; }
    void addTrauma(float amount);

    Vec2 view(float alpha) const { return lerp(previous_, position_, alpha); }  // top-left, unrounded
    Vec2 shake(float scale) const { return shake_ * scale; }
    float trauma() const { return trauma_; }
    Vec2 focus() const { return focus_; }
    float lookahead() const { return look_; }

private:
    Vec2 clampToRoom(Vec2 topLeft, const Rect& bounds) const;

    Vec2 position_{};
    Vec2 previous_{};
    Vec2 focus_{};
    float look_ = 0.0f;
    float lookDown_ = 0.0f;
    Vec2 hint_{};
    int fastFallTicks_ = 0;
    float trauma_ = 0.0f;
    float time_ = 0.0f;
    Vec2 shake_{};
};

}  // namespace ss
