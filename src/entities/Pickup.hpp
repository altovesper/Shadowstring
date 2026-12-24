#pragma once

#include <string>

#include "data/Rows.hpp"
#include "entities/Entity.hpp"

namespace ss {

// Something lying in a room to be picked up once per save: a pouch of
// Keping or a charm. Drawn in code from the shared palette.
class Pickup final : public Entity {
public:
    Pickup(const PickupRow& row, std::string spawnId, Vec2 feet);

    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;
    Rect bounds() const override { return {position_.x - 9.0f, position_.y - 18.0f, 18.0f, 18.0f}; }

    const PickupRow& row() const { return row_; }
    const std::string& spawnId() const { return spawnId_; }
    void take() { alive_ = false; }
    float glow() const;

private:
    const PickupRow& row_;
    std::string spawnId_;
    float time_ = 0.0f;
};

// The camp's unattended stall: a counter, an honesty box and a rolled map
// of the forest for 30 Keping. No keeper; the sign says what to do.
class Stall final : public Entity {
public:
    static constexpr int kMapPrice = 30;

    explicit Stall(Vec2 feet) : Entity(Kind::Shop) { teleport(feet); }

    void settle(TickContext& ctx) override { time_ += ctx.dt; }
    void draw(RenderContext& rc) const override;
    Rect bounds() const override { return {position_.x - 30.0f, position_.y - 52.0f, 60.0f, 52.0f}; }
    // Where the lantern hangs, for the warm point light.
    Vec2 lantern() const { return position_ + Vec2{24.0f, -40.0f}; }
    void setSold(bool sold) { sold_ = sold; }
    bool sold() const { return sold_; }

private:
    float time_ = 0.0f;
    bool sold_ = false;
};

}  // namespace ss
