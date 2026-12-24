#include "fsm/BossStates.hpp"

#include <cmath>

#include "core/EventBus.hpp"
#include "entities/Player.hpp"
#include "fx/Particles.hpp"

namespace ss {
namespace {

using Id = BossStateId;
using BState = State<Boss, BossStateId>;

// Before the hero crosses into the arena: the boss stands still, its
// threads not yet lowered.
class DormantState final : public BState {
public:
    void enter(Boss& b) override { b.animator.play(AnimId::Fall); }
    Id tick(Boss& b) override {
        b.applyGravity();
        return Id::Dormant;
    }
    const char* name() const override { return "Dormant"; }
};

// The name card plays over the arena; the threads unroll behind it.
class IntroState final : public BState {
public:
    void enter(Boss& b) override {
        b.animator.play(AnimId::Fall);
        t_ = 0;
    }
    Id tick(Boss& b) override {
        b.applyGravity();
        b.facePlayer();
        if (b.hang_ < 0.5f) b.animator.play(AnimId::Idle);
        if (++t_ >= b.introLength_) return Id::Idle;
        return Id::Intro;
    }
    const char* name() const override { return "Intro"; }

private:
    int t_ = 0;
};

// Between attacks: drift to a chosen range, then choose a blow. From the
// second string on, the Hexer sometimes steps back to cast instead of
// closing in, so the volley has room to happen.
class IdleState final : public BState {
public:
    void enter(Boss& b) override {
        b.idleTicks_ = 0;
        b.animator.play(AnimId::Idle);
        bool caster = b.phaseIndex() >= 1 && (b.hasCtx() && b.ctx().rng.next() % 2 == 0);
        b.standoff_ = caster ? 150.0f : 80.0f;
    }
    Id tick(Boss& b) override {
        b.applyGravity();
        b.facePlayer();
        float speed = b.phase().row->speedScale;
        ++b.idleTicks_;
        float d = b.distanceToPlayer();
        float heroX = b.ctx().player != nullptr ? b.ctx().player->position().x : b.position().x;
        if (std::fabs(d) > b.standoff_ + 10.0f) {
            b.walkToward(heroX, 38.0f * speed);
            b.animator.play(AnimId::Run);
        } else if (std::fabs(d) < b.standoff_ - 40.0f && b.standoff_ > 100.0f) {
            // Back away, still facing the hero.
            b.walkToward(b.position().x - (d > 0.0f ? 1.0f : -1.0f) * 50.0f, 46.0f * speed);
            b.animator.play(AnimId::Run);
        } else {
            b.body.velocity.x = approach(b.body.velocity.x, 0.0f, 400.0f * b.ctx().dt);
            b.animator.play(AnimId::Idle);
        }
        int wait = static_cast<int>(48.0f / speed);
        if (b.idleTicks_ >= wait && b.pickAttack()) return Id::Attack;
        return Id::Idle;
    }
    const char* name() const override { return "Idle"; }
};

class AttackState final : public BState {
public:
    Id tick(Boss& b) override {
        b.applyGravity();
        b.tickAttack();
        if (b.attack_ == nullptr) return Id::Idle;
        return Id::Attack;
    }
    void exit(Boss& b) override {
        if (b.attack_ != nullptr) b.endAttack();
    }
    const char* name() const override { return "Attack"; }
};

// A string has snapped: the boss reels and can be struck freely.
class StaggerState final : public BState {
public:
    void enter(Boss& b) override {
        b.animator.play(AnimId::Hurt, true);
        b.body.velocity.x = -sign(b.facing) * 90.0f;
        b.fade_ = 1.0f;
    }
    Id tick(Boss& b) override {
        b.applyGravity();
        b.body.velocity.x = approach(b.body.velocity.x, 0.0f, 300.0f * b.ctx().dt);
        // Loop the short hurt strip while reeling.
        if (b.animator.finished()) b.animator.play(AnimId::Hurt, true);
        if (--b.staggerTicks_ <= 0) return Id::Idle;
        return Id::Stagger;
    }
    const char* name() const override { return "Stagger"; }
};

class DefeatedState final : public BState {
public:
    void enter(Boss& b) override {
        b.animator.play(AnimId::Death, true);
        b.deathTicks_ = 0;
        b.fade_ = 1.0f;
        b.body.velocity.x = 0.0f;
    }
    Id tick(Boss& b) override {
        b.applyGravity();
        ++b.deathTicks_;
        return Id::Defeated;
    }
    const char* name() const override { return "Defeated"; }
};

}  // namespace

void installBossStates(BossFsm& fsm) {
    fsm.add(Id::Dormant, std::make_unique<DormantState>());
    fsm.add(Id::Intro, std::make_unique<IntroState>());
    fsm.add(Id::Idle, std::make_unique<IdleState>());
    fsm.add(Id::Attack, std::make_unique<AttackState>());
    fsm.add(Id::Stagger, std::make_unique<StaggerState>());
    fsm.add(Id::Defeated, std::make_unique<DefeatedState>());
}

}  // namespace ss
