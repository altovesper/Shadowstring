#pragma once

#include <memory>

#include "combat/HitInfo.hpp"
#include "components/Animator.hpp"
#include "components/Health.hpp"
#include "components/Hurtbox.hpp"
#include "components/PhysicsBody.hpp"
#include "controllers/Controller.hpp"
#include "entities/Entity.hpp"

namespace ss {

// Anything that moves, fights and can be hurt. Built from components held
// by value, plus one owned controller.
class Actor : public Entity {
public:
    Actor(Kind kind, Team team) : Entity(kind) { hurtbox.team = team; }

    PhysicsBody body;
    Animator animator;
    Hurtbox hurtbox;
    Health health;
    Facing facing = Facing::Right;
    int flashTicks = 0;

    void setController(std::unique_ptr<Controller> c) { controller_ = std::move(c); }
    Controller* controller() const { return controller_.get(); }

    void think(TickContext& ctx) override {
        if (!controller_) return;
        for (const Command& c : controller_->poll(*this, ctx)) apply(c);
    }

    // Applies damage unless the actor is invulnerable; subclasses react in onHit.
    HitResult takeHit(const HitInfo& hit, TickContext& ctx) {
        if (!hurtbox.vulnerable() || health.dead()) return {};
        health.damage(hit.damage);
        onHit(hit, ctx);
        return {true, health.dead()};
    }

    void frozenTick() override {
        if (flashTicks > 0) --flashTicks;
    }

    Rect bounds() const override { return body.worldBox(position_); }
    Rect hurtRect() const { return hurtbox.world(position_, facing); }
    Team team() const { return hurtbox.team; }

protected:
    virtual void apply(const Command& cmd) = 0;
    virtual void onHit(const HitInfo& hit, TickContext& ctx) = 0;

    std::unique_ptr<Controller> controller_;
};

}  // namespace ss
