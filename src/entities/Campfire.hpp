#pragma once

#include "entities/Entity.hpp"

namespace ss {

// Perapian: the rest point the hero rises at. Drawn in code (logs, flame
// particles and a flickering light) so the only warm thing in the forest
// is the fire, as the art direction asks.
class Campfire final : public Entity {
public:
    explicit Campfire(Vec2 feet) : Entity(Kind::Campfire) { teleport(feet); }

    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;
    Rect bounds() const override { return {position_.x - 10.0f, position_.y - 12.0f, 20.0f, 12.0f}; }
    float flicker() const { return flicker_; }

private:
    float flicker_ = 1.0f;
    float phase_ = 0.0f;
};

}  // namespace ss
