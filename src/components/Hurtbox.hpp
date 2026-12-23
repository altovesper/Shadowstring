#pragma once

#include "core/EntityId.hpp"
#include "core/Math.hpp"

namespace ss {

// Where an actor can be struck. Kept smaller than the drawn figure so
// near misses read as misses.
struct Hurtbox {
    Team team = Team::Enemy;
    Rect local{};
    int invulnerableTicks = 0;

    Rect world(Vec2 feet, Facing facing) const { return orient(local, facing).translated(feet); }
    bool vulnerable() const { return invulnerableTicks <= 0; }
};

}  // namespace ss
