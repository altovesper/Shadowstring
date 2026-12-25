#pragma once

#include "controllers/Controller.hpp"

namespace ss {

// Senses the hero and the ground ahead and turns that into commands for a
// patrolling melee monster: walk the beat, turn at ledges and walls, stop
// short when it first notices the hero, close in, swing, back off after
// the swing, and pace in and out of reach while its arm is cooling.
class AiController final : public Controller {
public:
    CommandList poll(const Actor& actor, const TickContext& ctx) override;
    bool hasTarget() const { return aggro_; }

private:
    float patrolDir_ = 1.0f;
    int pauseTicks_ = 0;
    int cooldown_ = 40;
    int noticeTicks_ = 0;   // the double take when the hero is first seen
    int retreatTicks_ = 0;  // backing off after a swing
    bool aggro_ = false;
    bool initialised_ = false;
};

// A flyer (Mata Terbang): drifts around its post, and when the hero comes
// near it hangs above and to one side of them, then dives along a line it
// shows with an ember flash first.
class FlyerController final : public Controller {
public:
    CommandList poll(const Actor& actor, const TickContext& ctx) override;

private:
    float time_ = 0.0f;
    float side_ = -1.0f;
    int cooldown_ = 90;
    int dodgeTicks_ = 0;  // jinking up and away from a swing
    bool aggro_ = false;
};

}  // namespace ss
