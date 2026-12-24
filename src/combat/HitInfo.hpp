#pragma once

#include "core/EntityId.hpp"
#include "core/Math.hpp"

namespace ss {

struct HitInfo {
    EntityId attacker;
    int damage = 1;
    float knockbackX = 0.0f;  // signed, away from the attacker
    float knockbackY = 0.0f;
    Vec2 point{};
};

struct HitResult {
    bool landed = false;
    bool killed = false;
};

}  // namespace ss
