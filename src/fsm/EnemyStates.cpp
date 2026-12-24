#include "fsm/EnemyStates.hpp"

#include <cmath>

#include "fx/Particles.hpp"

namespace ss {
namespace {

using Id = EnemyStateId;
using EState = State<Enemy, EnemyStateId>;
constexpr float kDecel = 900.0f;

class PatrolState final : public EState {
public:
    void enter(Enemy& e) override { e.animator.play(AnimId::Idle); }
    Id tick(Enemy& e) override {
        if (e.intent_.attack) return Id::Windup;
        if (e.intent_.hasTarget) return Id::Chase;
        e.walk(std::fabs(e.intent_.moveX));
        e.applyGravity();
        e.animator.play(std::fabs(e.body.velocity.x) > 4.0f ? AnimId::Run : AnimId::Idle);
        return Id::Patrol;
    }
    const char* name() const override { return "Patrol"; }
};

class ChaseState final : public EState {
public:
    void enter(Enemy& e) override { e.animator.play(AnimId::Run); }
    Id tick(Enemy& e) override {
        if (e.intent_.attack) return Id::Windup;
        if (!e.intent_.hasTarget) return Id::Patrol;
        e.walk(std::fabs(e.intent_.moveX));
        e.applyGravity();
        e.animator.play(std::fabs(e.body.velocity.x) > 4.0f ? AnimId::Run : AnimId::Idle);
        return Id::Chase;
    }
    const char* name() const override { return "Chase"; }
};

class WindupState final : public EState {
public:
    void enter(Enemy& e) override {
        e.facePlayer();
        e.intent_.attack = false;
        e.attackBox().start(e.attack_);
        const FrameData& f = *e.attack_;
        // Six wind-up frames, two swing frames in the LuizMelo monster sheets.
        e.animator.playSynced(AnimId::Attack1, f.startup, f.active, f.recovery, 6, 2);
        e.telegraphTicks_ = 4;
    }
    Id tick(Enemy& e) override {
        e.body.velocity.x = approach(e.body.velocity.x, 0.0f, kDecel * e.ctx().dt);
        e.applyGravity();
        // A flyer rears back a little before it dives.
        if (e.flyer()) e.body.velocity.y = -10.0f;
        int t = e.attackBox().tick();
        // Second flash just before the blade comes out.
        if (t == e.attack_->startup - 6) e.telegraphTicks_ = 3;
        if (t >= e.attack_->startup - 1) return Id::Strike;
        return Id::Windup;
    }
    const char* name() const override { return "Windup"; }
};

class StrikeState final : public EState {
public:
    void enter(Enemy& e) override {
        if (e.flyer()) e.startDive();
        else e.body.velocity.x = sign(e.facing) * e.archetype().moveSpeed * 1.4f;
    }
    Id tick(Enemy& e) override {
        // A dive keeps its line until the window closes, slowing a little.
        float decel = e.flyer() ? kDecel * 0.25f : kDecel;
        e.body.velocity.x = approach(e.body.velocity.x, 0.0f, decel * e.ctx().dt);
        if (e.flyer()) e.body.velocity.y = approach(e.body.velocity.y, 0.0f, decel * e.ctx().dt);
        e.applyGravity();
        if (e.attackBox().tick() >= e.attack_->activeEnd() - 1) return Id::Recover;
        return Id::Strike;
    }
    const char* name() const override { return "Strike"; }
};

class RecoverState final : public EState {
public:
    Id tick(Enemy& e) override {
        e.body.velocity.x = approach(e.body.velocity.x, 0.0f, kDecel * e.ctx().dt);
        e.applyGravity();
        if (e.attackBox().tick() >= e.attack_->total() - 1) return e.intent_.hasTarget ? Id::Chase : Id::Patrol;
        return Id::Recover;
    }
    void exit(Enemy& e) override {
        e.attackBox().stop();
        e.intent_.attack = false;
    }
    const char* name() const override { return "Recover"; }
};

class HurtState final : public EState {
public:
    void enter(Enemy& e) override {
        e.attackBox().stop();
        e.animator.play(AnimId::Hurt, true);
        e.stunTicks_ = 18;
    }
    Id tick(Enemy& e) override {
        e.applyGravity();
        if (--e.stunTicks_ <= 0) {
            e.intent_.attack = false;
            return Id::Chase;
        }
        return Id::Hurt;
    }
    const char* name() const override { return "Hurt"; }
};

class DeadState final : public EState {
public:
    void enter(Enemy& e) override {
        e.attackBox().stop();
        e.animator.play(AnimId::Death, true);
        e.deathTicks_ = 0;
    }
    Id tick(Enemy& e) override {
        e.applyGravity();
        e.body.velocity.x = approach(e.body.velocity.x, 0.0f, kDecel * 0.5f * e.ctx().dt);
        if (++e.deathTicks_ == 70) e.finishDeath();
        return Id::Dead;
    }
    const char* name() const override { return "Dead"; }
};

}  // namespace

void installEnemyStates(EnemyFsm& fsm) {
    fsm.add(Id::Patrol, std::make_unique<PatrolState>());
    fsm.add(Id::Chase, std::make_unique<ChaseState>());
    fsm.add(Id::Windup, std::make_unique<WindupState>());
    fsm.add(Id::Strike, std::make_unique<StrikeState>());
    fsm.add(Id::Recover, std::make_unique<RecoverState>());
    fsm.add(Id::Hurt, std::make_unique<HurtState>());
    fsm.add(Id::Dead, std::make_unique<DeadState>());
}

}  // namespace ss
