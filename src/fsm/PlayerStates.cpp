#include <algorithm>
#include "fsm/PlayerStates.hpp"

#include <cmath>

#include "core/EventBus.hpp"
#include "core/Tuning.hpp"
#include "fx/Particles.hpp"

namespace ss {
namespace {

using Id = PlayerStateId;
using PState = State<Player, PlayerStateId>;
namespace mv = tuning::move;

bool moving(const Player& p) { return std::fabs(p.intent_.moveX) > 0.1f; }
Id restingState(const Player& p) { return moving(p) ? Id::Run : Id::Idle; }

class IdleState final : public PState {
public:
    void enter(Player& p) override { p.animator.play(AnimId::Idle); }
    Id tick(Player& p) override {
        if (!p.body.grounded) return Id::Fall;
        if (Id a = p.groundedActions(Id::Idle); a != Id::Idle) return a;
        p.runControl(1.0f);
        return moving(p) ? Id::Run : Id::Idle;
    }
    const char* name() const override { return "Idle"; }
};

class RunState final : public PState {
public:
    void enter(Player& p) override {
        p.animator.play(AnimId::Run);
        step_ = 0;
    }
    Id tick(Player& p) override {
        if (!p.body.grounded) return Id::Fall;
        if (Id a = p.groundedActions(Id::Run); a != Id::Run) return a;
        p.runControl(1.0f);
        // A puff of dust on each footfall (frames 2 and 6 of the cycle).
        int f = p.animator.frame();
        if ((f == 2 || f == 6) && f != step_) p.ctx().particles.dust(p.position(), sign(p.facing), p.ctx().rng, 2);
        step_ = f;
        if (!moving(p) && std::fabs(p.body.velocity.x) < 4.0f) return Id::Idle;
        return Id::Run;
    }
    const char* name() const override { return "Run"; }

private:
    int step_ = 0;
};

class JumpState final : public PState {
public:
    void enter(Player& p) override {
        p.consumeJump();
        p.body.velocity.y = -mv::kJumpVelocity;
        p.jumpCut_ = false;
        p.animator.play(AnimId::Jump, true);
        p.ctx().particles.dust(p.position(), 0.0f, p.ctx().rng, 5);
        p.ctx().bus.publish(PlayerMoved{PlayerMoved::Kind::Jump, p.position()});
    }
    Id tick(Player& p) override {
        // Variable height: letting go early cuts the rise once.
        if (!p.intent_.jumpHeld && !p.jumpCut_ && p.body.velocity.y < 0.0f) {
            p.body.velocity.y *= mv::kJumpCut;
            p.jumpCut_ = true;
        }
        if (p.canDash()) return Id::Dash;
        if (p.wantsAttack()) return Id::Attack;
        p.runControl(mv::kAirControl);
        p.applyGravity();
        if (p.body.velocity.y >= 0.0f) return Id::Fall;
        return Id::Jump;
    }
    const char* name() const override { return "Jump"; }
};

class FallState final : public PState {
public:
    void enter(Player& p) override { p.animator.play(AnimId::Fall); }
    Id tick(Player& p) override {
        if (p.body.grounded) return Id::Land;
        if (p.canJump()) return Id::Jump;  // coyote time
        if (p.canDash()) return Id::Dash;
        if (p.wantsAttack()) return Id::Attack;
        p.runControl(mv::kAirControl);
        p.applyGravity();
        return Id::Fall;
    }
    const char* name() const override { return "Fall"; }
};

class LandState final : public PState {
public:
    void enter(Player& p) override {
        t_ = 0;
        p.animator.play(AnimId::Idle, true);
        float impact = std::clamp(p.fallSpeedAtLanding_ / mv::kMaxFall, 0.0f, 1.0f);
        p.ctx().particles.dust(p.position(), 0.0f, p.ctx().rng, 3 + static_cast<int>(impact * 7.0f));
        if (impact > 0.8f) p.ctx().particles.smokePuff(p.position() + Vec2{0.0f, -10.0f}, false);
        // A step down off a ledge lip is not a landing worth a thud.
        if (impact > 0.25f) p.ctx().bus.publish(PlayerMoved{PlayerMoved::Kind::Land, p.position(), impact});
    }
    Id tick(Player& p) override {
        if (!p.body.grounded) return Id::Fall;
        // A jump pressed just before touching down fires here (jump buffer).
        if (Id a = p.groundedActions(Id::Land); a != Id::Land) return a;
        p.runControl(1.0f);
        if (++t_ >= mv::kLandTicks) return restingState(p);
        return Id::Land;
    }
    const char* name() const override { return "Land"; }

private:
    int t_ = 0;
};

class AttackState final : public PState {
public:
    void enter(Player& p) override {
        p.intent_.attackBuffer = 0;
        air_ = !p.body.grounded;
        if (const FrameData* f = directional(p)) {
            begin(p, f, f == p.attacks.up ? AnimId::Attack2 : AnimId::Attack1);
        } else if (air_) {
            begin(p, p.attacks.air, AnimId::Attack1);
        } else if (p.comboWindow_ > 0) {
            begin(p, p.attacks.combo, AnimId::Attack2);
        } else {
            begin(p, p.attacks.slash, AnimId::Attack1);
        }
        p.comboWindow_ = 0;
    }
    Id tick(Player& p) override {
        int t = p.attackBox().tick();
        if (air_) {
            p.runControl(mv::kAirControl * 0.6f, false);
            p.applyGravity();
            // Touching down after the swing cancels the rest of the recovery.
            if (p.body.grounded && t >= frames_->activeEnd()) return Id::Land;
        } else {
            // The spin carries the hero a step forward; the other hits plant the feet.
            float drift = frames_ == p.attacks.finish && t < frames_->activeEnd() ? sign(p.facing) * 70.0f : 0.0f;
            p.body.velocity.x = approach(p.body.velocity.x, drift, mv::kGroundDecel * 0.6f * p.ctx().dt);
            if (!p.body.grounded) return Id::Fall;
        }
        if (frames_->canCancel(t)) {
            if (p.canDash()) return Id::Dash;
            if (p.canJump()) return Id::Jump;
            if (p.wantsAttack()) {
                // Up or down always wins; otherwise the ground chain is
                // slash, then the reverse cut, then the spin.
                if (const FrameData* f = directional(p)) {
                    p.intent_.attackBuffer = 0;
                    begin(p, f, f == p.attacks.up ? AnimId::Attack2 : AnimId::Attack1);
                    return Id::Attack;
                }
                if (!air_ && frames_ == p.attacks.slash) {
                    p.intent_.attackBuffer = 0;
                    begin(p, p.attacks.combo, AnimId::Attack2);
                    return Id::Attack;
                }
                if (!air_ && frames_ == p.attacks.combo) {
                    p.intent_.attackBuffer = 0;
                    begin(p, p.attacks.finish, AnimId::Attack3, 4, 1);
                    return Id::Attack;
                }
            }
        }
        if (t >= frames_->total() - 1) {
            if (frames_ == p.attacks.slash) p.comboWindow_ = tuning::combat::kComboWindowTicks;
            return p.body.grounded ? restingState(p) : Id::Fall;
        }
        return Id::Attack;
    }
    void exit(Player& p) override { p.attackBox().stop(); }
    const char* name() const override { return "Attack"; }

private:
    // Holding up strikes overhead anywhere; holding down strikes below,
    // but only in the air.
    const FrameData* directional(const Player& p) const {
        if (p.intent_.lookY < -0.5f) return p.attacks.up;
        if (!p.body.grounded && p.intent_.lookY > 0.5f) return p.attacks.down;
        return nullptr;
    }
    void begin(Player& p, const FrameData* f, AnimId anim, int windup = 3, int swing = 3) {
        frames_ = f;
        p.attackBox().start(f);
        // The swish leads the active frames by the startup (33 to 50 ms),
        // about the rise time of the sample, so its peak lands on the arc.
        p.ctx().bus.publish(PlayerMoved{PlayerMoved::Kind::Swing, p.position()});
        // Hero Knight slashes: three wind-up frames, three swing frames, one
        // recovery frame; the spin has four wind-up frames and one swing.
        p.animator.playSynced(anim, f->startup, f->active, f->recovery, windup, swing);
        if (!air_ && std::fabs(p.intent_.moveX) > 0.1f)
            p.facing = p.intent_.moveX > 0.0f ? Facing::Right : Facing::Left;
    }
    const FrameData* frames_ = nullptr;
    bool air_ = false;
};

class DashState final : public PState {
public:
    void enter(Player& p) override {
        if (moving(p)) p.facing = p.intent_.moveX > 0.0f ? Facing::Right : Facing::Left;
        p.dashPhased_ = p.consumeDash();
        t_ = 0;
        p.dashTicks_ = mv::kDashTicks;
        // The first stroke of Lesat passes through blows and monsters; the
        // chained second stroke does not.
        if (p.dashPhased_) p.hurtbox.invulnerableTicks = std::max(p.hurtbox.invulnerableTicks, mv::kDashTicks + 2);
        p.body.velocity = {sign(p.facing) * mv::kDashSpeed, 0.0f};
        p.animator.play(AnimId::Dash, true);
        p.ctx().bus.publish(PlayerMoved{PlayerMoved::Kind::Dash, p.position()});
        p.ctx().particles.smokePuff(p.position() + Vec2{-sign(p.facing) * 8.0f, -12.0f}, p.facing == Facing::Left);
    }
    Id tick(Player& p) override {
        p.body.velocity = {sign(p.facing) * mv::kDashSpeed, 0.0f};
        ++t_;
        if (t_ >= mv::kDashTicks) {
            p.body.velocity.x = sign(p.facing) * mv::kRunSpeed * (moving(p) ? 1.0f : 0.5f);
            return p.body.grounded ? restingState(p) : Id::Fall;
        }
        return Id::Dash;
    }
    void exit(Player& p) override { p.dashTicks_ = 0; }
    const char* name() const override { return "Dash"; }

private:
    int t_ = 0;
};

class HealState final : public PState {
public:
    void enter(Player& p) override {
        p.healTicks_ = 0;
        p.animator.play(AnimId::Idle);
    }
    Id tick(Player& p) override {
        if (!p.intent_.healHeld || !p.body.grounded) return Id::Idle;
        p.body.velocity.x = approach(p.body.velocity.x, 0.0f, mv::kGroundDecel * p.ctx().dt);
        ++p.healTicks_;
        if (p.healTicks_ % 3 == 0) p.ctx().particles.flame(p.position() + Vec2{0.0f, -6.0f}, p.ctx().rng);
        if (p.healTicks_ >= tuning::combat::kHealTicks) {
            p.spendEmberForHeal();
            return Id::Idle;
        }
        return Id::Heal;
    }
    void exit(Player& p) override { p.healTicks_ = 0; }
    const char* name() const override { return "Heal"; }
};

class HurtState final : public PState {
public:
    void enter(Player& p) override { p.animator.play(AnimId::Hurt, true); }
    Id tick(Player& p) override {
        p.applyGravity();
        p.body.velocity.x = approach(p.body.velocity.x, 0.0f, mv::kGroundDecel * 0.25f * p.ctx().dt);
        if (p.controlLock_ <= 0) return p.body.grounded ? restingState(p) : Id::Fall;
        return Id::Hurt;
    }
    const char* name() const override { return "Hurt"; }
};

class DeadState final : public PState {
public:
    void enter(Player& p) override {
        p.animator.play(AnimId::Death, true);
        p.attackBox().stop();
    }
    Id tick(Player& p) override {
        p.applyGravity();
        p.body.velocity.x = approach(p.body.velocity.x, 0.0f, mv::kGroundDecel * 0.2f * p.ctx().dt);
        return Id::Dead;
    }
    const char* name() const override { return "Dead"; }
};

class RestState final : public PState {
public:
    void enter(Player& p) override { p.animator.play(AnimId::Rest, true); }
    Id tick(Player& p) override {
        p.applyGravity();
        p.body.velocity.x = 0.0f;
        return Id::Rest;  // the world calls rise() when the rest ends
    }
    void exit(Player& p) override { p.animator.play(AnimId::Idle, true); }
    const char* name() const override { return "Rest"; }
};

}  // namespace

void installPlayerStates(PlayerFsm& fsm) {
    fsm.add(Id::Rest, std::make_unique<RestState>());
    fsm.add(Id::Idle, std::make_unique<IdleState>());
    fsm.add(Id::Run, std::make_unique<RunState>());
    fsm.add(Id::Jump, std::make_unique<JumpState>());
    fsm.add(Id::Fall, std::make_unique<FallState>());
    fsm.add(Id::Land, std::make_unique<LandState>());
    fsm.add(Id::Attack, std::make_unique<AttackState>());
    fsm.add(Id::Dash, std::make_unique<DashState>());
    fsm.add(Id::Heal, std::make_unique<HealState>());
    fsm.add(Id::Hurt, std::make_unique<HurtState>());
    fsm.add(Id::Dead, std::make_unique<DeadState>());
}

}  // namespace ss
