#pragma once

#include "core/Math.hpp"

namespace ss {

class Tilemap;

struct SweepResult {
    Rect box;               // final world box
    bool hitX = false;
    bool hitY = false;
    bool landed = false;    // stopped while moving down
    bool bumpedHead = false;
    float corrected = 0.0f; // horizontal nudge from corner correction
};

// Moves an axis-aligned box through the tile grid, X then Y, stopping at
// the first solid tile along each axis. The sweep walks every tile column
// or row the leading edge crosses, so no speed can tunnel through a tile.
// When rising into a ceiling corner, the box slides up to `cornerPx`
// sideways instead of stopping dead.
SweepResult sweepAABB(const Tilemap& tiles, Rect box, Vec2 delta, int cornerPx = 0);

// Collision box and velocity of an actor. The position it moves is the
// actor's feet (bottom centre); `collider` is relative to that point.
class PhysicsBody {
public:
    Vec2 velocity{};
    Rect collider{-6.0f, -40.0f, 12.0f, 40.0f};
    bool grounded = false;
    int cornerCorrectionPx = 0;

    Rect worldBox(Vec2 feet) const { return collider.translated(feet); }
    SweepResult integrate(Vec2& feet, const Tilemap& tiles, float dt);
};

}  // namespace ss
