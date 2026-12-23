#pragma once

#include "controllers/Controller.hpp"

namespace ss {

// Senses the hero and the ground ahead and turns that into commands for a
// patrolling melee monster: walk the beat, turn at ledges and walls, chase
// when the hero comes close, swing when in reach.
class AiController final : public Controller {
public:
    CommandList poll(const Actor& actor, const TickContext& ctx) override;
    bool hasTarget() const { return aggro_; }

private:
    float patrolDir_ = 1.0f;
    int pauseTicks_ = 0;
    int cooldown_ = 40;
    bool aggro_ = false;
    bool initialised_ = false;
};

}  // namespace ss
