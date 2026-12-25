#pragma once

#include "abilities/Ability.hpp"
#include "core/Tuning.hpp"

namespace ss {

// Lesat: a short burst with gravity off. It comes in two strokes
// (decided with the project owner, 25 Dec 2026):
//  - the first stroke phases through: the hero cannot be hit and passes
//    through monsters, then the stroke needs a cooldown to come back;
//  - while that cooldown runs, one more stroke can be chained, but it is
//    an ordinary dash that can be hit.
// In the air at most two strokes are allowed before the hero lands.
class Dash final : public Ability {
public:
    static constexpr int kMaxAirStrokes = 2;

    AbilityId id() const override { return AbilityId::Dash; }
    void tick(Player&) override {
        if (gapTicks_ > 0) --gapTicks_;
        if (phaseCooldown_ > 0 && --phaseCooldown_ == 0) chainReady_ = false;
    }
    void onLand(Player&) override { airStrokes_ = 0; }

    bool ready(bool grounded) const {
        if (gapTicks_ > 0) return false;
        if (!grounded && airStrokes_ >= kMaxAirStrokes) return false;
        return phaseCooldown_ == 0 || chainReady_;
    }
    // Spends a stroke and says whether it is the phasing one.
    bool consume(bool grounded) {
        bool phase = phaseCooldown_ == 0;
        if (phase) {
            phaseCooldown_ = tuning::move::kDashCooldownTicks;
            chainReady_ = true;
        } else {
            chainReady_ = false;
        }
        gapTicks_ = tuning::move::kDashTicks + 4;
        if (!grounded) ++airStrokes_;
        lastPhased_ = phase;
        return phase;
    }
    bool lastPhased() const { return lastPhased_; }
    int cooldown() const { return phaseCooldown_; }
    bool phaseReady() const { return phaseCooldown_ == 0; }

private:
    int phaseCooldown_ = 0;
    int gapTicks_ = 0;
    int airStrokes_ = 0;
    bool chainReady_ = false;
    bool lastPhased_ = false;
};

}  // namespace ss
