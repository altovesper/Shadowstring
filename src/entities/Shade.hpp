#pragma once

#include "components/Animator.hpp"
#include "entities/Entity.hpp"

namespace ss {

// Bayang: the hero's shadow, left where they fell, holding the Keping they
// carried. Touching it gives them back (docs/FONDASI.md 7.5).
class Shade final : public Entity {
public:
    Shade(Vec2 feet, int shards, const AnimSet* heroAnims);

    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;
    Rect bounds() const override { return {position_.x - 10.0f, position_.y - 40.0f, 20.0f, 40.0f}; }
    int shards() const { return shards_; }
    void collect() { alive_ = false; }

private:
    Animator animator_;
    int shards_ = 0;
    float time_ = 0.0f;
};

// The reward a boss leaves: a Keping-shaped ember that grants an ability.
class AbilityReward final : public Entity {
public:
    explicit AbilityReward(Vec2 at) : Entity(Kind::Reward) { teleport(at); }

    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;
    Rect bounds() const override { return {position_.x - 8.0f, position_.y - 26.0f, 16.0f, 26.0f}; }
    void collect() { alive_ = false; }
    int age() const { return age_; }

private:
    int age_ = 0;
    float time_ = 0.0f;
};

}  // namespace ss
