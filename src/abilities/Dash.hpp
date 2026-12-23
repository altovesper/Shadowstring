#pragma once

#include "abilities/Ability.hpp"
#include "core/Tuning.hpp"

namespace ss {

// Lesat: a short burst with gravity off, once per airtime, with a cooldown.
class Dash final : public Ability {
public:
    AbilityId id() const override { return AbilityId::Dash; }
    void tick(Player&) override {
        if (cooldownTicks_ > 0) --cooldownTicks_;
    }
    void onLand(Player&) override { usedInAir_ = false; }

    bool ready(bool grounded) const { return cooldownTicks_ == 0 && (grounded || !usedInAir_); }
    void consume(bool grounded) {
        cooldownTicks_ = tuning::move::kDashCooldownTicks;
        if (!grounded) usedInAir_ = true;
    }
    int cooldown() const { return cooldownTicks_; }

private:
    int cooldownTicks_ = 0;
    bool usedInAir_ = false;
};

}  // namespace ss
