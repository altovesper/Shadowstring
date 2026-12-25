#include "entities/Player.hpp"

#include <cmath>

#include "abilities/Dash.hpp"
#include "core/EventBus.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "factories/AttackLibrary.hpp"
#include "fsm/PlayerStates.hpp"
#include "fx/Particles.hpp"
#include "fx/SlashArc.hpp"
#include "render/SpriteShader.hpp"

namespace ss {

namespace mv = tuning::move;
namespace cb = tuning::combat;

Player::Player(const AttackLibrary& lib, const AnimSet* anims) : Actor(Kind::Player, Team::Player) {
    // Measured from the Hero Knight art: the figure is about 51 px tall.
    // The body is narrower than the drawing and the hurtbox smaller still.
    body.collider = {-7.0f, -44.0f, 14.0f, 44.0f};
    body.cornerCorrectionPx = mv::kCornerCorrectionPx;
    hurtbox.local = {-6.0f, -38.0f, 12.0f, 34.0f};
    health = {cb::kPlayerMaxHp, cb::kPlayerMaxHp};
    emberMax_ = cb::kEmberMax;
    attacks.slash = &lib.get("attack.player.slash");
    attacks.combo = &lib.get("attack.player.slash_combo");
    attacks.air = &lib.get("attack.player.slash_air");
    attacks.finish = &lib.get("attack.player.slash_finish");
    attacks.up = &lib.get("attack.player.slash_up");
    attacks.down = &lib.get("attack.player.slash_down");
    animator.setSet(anims);
    installPlayerStates(fsm_);
}

void Player::spawnAt(Vec2 feet, Facing f) {
    teleport(feet);
    facing = f;
    body.velocity = {};
    body.grounded = false;
    health.current = health.max;
    hurtbox.invulnerableTicks = 60;  // a moment of grace after rising
    intent_ = {};
    controlLock_ = comboWindow_ = healTicks_ = dashTicks_ = 0;
    flashTicks = 0;
    attackBox_.stop();
    fsm_.start(*this, PlayerStateId::Fall);
}

void Player::apply(const Command& cmd) {
    switch (cmd.kind) {
        case Command::Kind::Move: intent_.moveX = cmd.value; break;
        case Command::Kind::Look: intent_.lookY = cmd.value; break;
        case Command::Kind::Jump:
            intent_.jumpBuffer = mv::kJumpBufferTicks;
            intent_.jumpHeld = true;
            break;
        case Command::Kind::ReleaseJump: intent_.jumpHeld = false; break;
        case Command::Kind::Attack: intent_.attackBuffer = mv::kAttackBufferTicks; break;
        case Command::Kind::Dash: intent_.dashBuffer = mv::kDashBufferTicks; break;
        case Command::Kind::Heal: intent_.healHeld = cmd.value > 0.5f; break;
        case Command::Kind::Hover: break;  // flyers only
    }
    if (controlLock_ > 0) intent_.moveX = 0.0f;
}

void Player::act(TickContext& ctx) {
    ctx_ = &ctx;
    abilities_.tick(*this);
    fsm_.tick(*this);
}

void Player::move(TickContext& ctx) {
    ctx_ = &ctx;
    bool wasGrounded = body.grounded;
    float vy = body.velocity.y;
    body.integrate(position_, ctx.tiles, ctx.dt);
    landedThisTick_ = !wasGrounded && body.grounded;
    if (landedThisTick_) {
        fallSpeedAtLanding_ = vy;
        abilities_.onLand(*this);
    }
    if (body.grounded) {
        coyote_ = mv::kCoyoteTicks;
    } else if (coyote_ > 0) {
        --coyote_;
    }
}

void Player::settle(TickContext& ctx) {
    ctx_ = &ctx;
    auto dec = [](int& v) {
        if (v > 0) --v;
    };
    dec(intent_.jumpBuffer);
    dec(intent_.attackBuffer);
    dec(intent_.dashBuffer);
    dec(controlLock_);
    dec(comboWindow_);
    dec(hurtbox.invulnerableTicks);
    dec(flashTicks);
    attackBox_.advance();
    int frameBefore = animator.frame();
    animator.advance();
    // Footsteps follow the run clip's contact frames, never a timer.
    if (fsm_.current() == PlayerStateId::Run && animator.current() == AnimId::Run && animator.frame() != frameBefore &&
        body.grounded) {
        if (const AnimClip* c = animator.clip())
            for (std::int8_t f : c->contactFrames)
                if (f == animator.frame()) ctx.bus.publish(PlayerMoved{PlayerMoved::Kind::Step, position_});
    }
    if (fsm_.current() == PlayerStateId::Dash && (++afterimageTick_ % 3) == 0) {
        if (const AnimClip* c = animator.clip())
            ctx.particles.afterimage(c->texture, animator.sourceRect(), position_, c->pivot, facing == Facing::Left);
    }
    ctx_ = nullptr;
}

void Player::runControl(float accelScale, bool allowTurn) {
    float dt = ctx_->dt;
    float target = intent_.moveX * mv::kRunSpeed;
    float& vx = body.velocity.x;
    if (std::fabs(intent_.moveX) > 0.1f) {
        // Turning around brakes and accelerates at once, so reversals feel sharp.
        bool reversing = vx * target < 0.0f;
        float accel = mv::kGroundAccel + (reversing ? mv::kGroundDecel : 0.0f);
        vx = approach(vx, target, accel * accelScale * dt);
        if (allowTurn) facing = intent_.moveX > 0.0f ? Facing::Right : Facing::Left;
    } else {
        vx = approach(vx, 0.0f, mv::kGroundDecel * accelScale * dt);
    }
}

void Player::applyGravity() {
    float& vy = body.velocity.y;
    float g = vy < 0.0f ? mv::kGravityUp : mv::kGravityDown;
    // Apex hang: holding jump near the top of the arc halves gravity.
    if (intent_.jumpHeld && std::fabs(vy) < mv::kApexSpeed) g *= mv::kApexGravityScale;
    vy = std::min(vy + g * ctx_->dt, mv::kMaxFall);
}

bool Player::canDash() const {
    if (intent_.dashBuffer <= 0) return false;
    auto* dash = abilities_.get<Dash>(AbilityId::Dash);
    return dash != nullptr && dash->ready(body.grounded);
}

bool Player::consumeDash() {
    intent_.dashBuffer = 0;
    if (auto* dash = abilities_.get<Dash>(AbilityId::Dash)) return dash->consume(body.grounded);
    return false;
}

void Player::spendEmberForHeal() {
    if (ember_ < cb::kHealCost || health.current >= health.max) return;
    ember_ -= cb::kHealCost;
    health.heal(1);
    if (ctx_ != nullptr) {
        ctx_->bus.publish(EmberChanged{ember_, -cb::kHealCost});
        ctx_->bus.publish(PlayerHealed{health.current});
        for (int i = 0; i < 10; ++i) ctx_->particles.flame(position_ + Vec2{0.0f, -20.0f}, ctx_->rng);
    }
}

void Player::rest() {
    health.current = health.max;
    ember_ = emberMax_;
    body.velocity = {};
    fsm_.change(*this, PlayerStateId::Rest);
}

void Player::rise() {
    if (fsm_.current() == PlayerStateId::Rest) fsm_.change(*this, PlayerStateId::Idle);
}

void Player::takeHazardDamage(TickContext& ctx) {
    if (dead()) return;
    health.current = std::max(0, health.current - 1);
    flashTicks = cb::kFlashTicks;
    body.velocity = {};
    ctx.bus.publish(HitEvent{EntityId{}, id(), position_ + Vec2{0.0f, -12.0f}, 1, health.dead(), true, 0.45f});
    if (health.dead()) {
        ctx.bus.publish(DeathEvent{id(), position_, 0, true});
        fsm_.change(*this, PlayerStateId::Dead);
    } else {
        fsm_.change(*this, PlayerStateId::Idle);
    }
}

PlayerStateId Player::groundedActions(PlayerStateId self) {
    if (canDash()) return PlayerStateId::Dash;
    if (wantsAttack()) return PlayerStateId::Attack;
    if (canJump()) return PlayerStateId::Jump;
    if (intent_.healHeld && ember_ >= cb::kHealCost && health.current < health.max && self != PlayerStateId::Heal)
        return PlayerStateId::Heal;
    return self;
}

void Player::onHitConfirmed(int emberGain, bool, TickContext& ctx) {
    int before = ember_;
    ember_ = std::min(emberMax_, ember_ + emberGain);
    if (ember_ != before) ctx.bus.publish(EmberChanged{ember_, ember_ - before});
    // Recoil sells the impact without moving the hero far.
    if (body.grounded) body.velocity.x = -sign(facing) * cb::kRecoilGround;
    // A downward strike bounces the hero off what it hits, and gives the
    // air strokes of Lesat back, so fights can stay off the ground.
    if (attackBox_.frames() == attacks.down) {
        body.velocity.y = -cb::kPogoSpeed;
        jumpCut_ = false;
        abilities_.onLand(*this);
    }
}

void Player::onHit(const HitInfo& hit, TickContext&) {
    float away = hit.knockbackX >= 0.0f ? 1.0f : -1.0f;
    body.velocity = {away * cb::kHurtKnockX, -cb::kHurtKnockY};
    controlLock_ = cb::kHurtLockTicks;
    hurtbox.invulnerableTicks = cb::kInvulnTicks;
    flashTicks = cb::kFlashTicks;
    intent_.moveX = 0.0f;
    fsm_.change(*this, health.dead() ? PlayerStateId::Dead : PlayerStateId::Hurt);
}

void Player::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    std::uint8_t alpha = 255;
    if (dashTicks_ > 0 && dashPhased_ && !dead()) {
        // Lesat leaves two fading after-images of moonlight behind the hero,
        // which also shows that the move cannot be hit.
        rc.shader.apply({.mix = 1.0f, .mixColor = palette::Rgba{0x8C, 0x93, 0xC8, 0xFF}, .hideArc = true});
        for (int k = 2; k >= 1; --k)
            animator.draw(at - Vec2{sign(facing) * 9.0f * static_cast<float>(k), 0.0f}, facing,
                          static_cast<std::uint8_t>(110 / k));
        rc.shader.reset();
    }
    if (hurtbox.invulnerableTicks > 0 && dashTicks_ == 0 && !dead()) {
        // 10 Hz blink; reduced motion swaps the blink for steady transparency.
        if (rc.settings.reducedMotion) {
            alpha = 153;
        } else if ((hurtbox.invulnerableTicks / 6) % 2 == 1) {
            alpha = 70;
        }
    }
    float flash = flashTicks > 0 ? (rc.settings.reducedMotion ? 0.6f : 1.0f) : 0.0f;
    // Moonlight rim on the lit side (the key light sits up and to the left)
    // and a 1 px ink edge on the shadow side, so the hero's own steel and
    // dark red stay untouched but the figure separates from the fog.
    if (alpha > 120 && !dead()) {
        rc.shader.apply({.mix = 1.0f, .mixColor = palette::Ink, .hideArc = true});
        animator.draw(at + Vec2{1.0f, 0.0f}, facing, static_cast<std::uint8_t>(alpha * 0.8f));
        animator.draw(at + Vec2{0.0f, 1.0f}, facing, static_cast<std::uint8_t>(alpha * 0.8f));
        rc.shader.apply({.mix = 1.0f, .mixColor = palette::Rgba{0xB8, 0xC4, 0xDC, 0xFF}, .hideArc = true});
        animator.draw(at + Vec2{-1.0f, 0.0f}, facing, static_cast<std::uint8_t>(alpha * 0.3f));
        animator.draw(at + Vec2{0.0f, -1.0f}, facing, static_cast<std::uint8_t>(alpha * 0.4f));
    }
    if (fsm_.current() == PlayerStateId::Heal) {
        float pulse = 0.25f + 0.2f * std::sin(static_cast<float>(healTicks_) * 0.35f);
        rc.shader.apply({.mix = pulse, .mixColor = palette::Ember, .hideArc = true});
    } else {
        rc.shader.apply({.mix = flash, .mixColor = palette::Bone, .hideArc = true});
    }
    animator.draw(at, facing, alpha);
    rc.shader.reset();

    // The blade trail, drawn over the figure.
    if (const FrameData* f = attackBox_.frames()) {
        const SlashArcShape& shape = f == attacks.combo    ? slash_shapes::kCombo
                                     : f == attacks.air    ? slash_shapes::kAir
                                     : f == attacks.finish ? slash_shapes::kSpin
                                     : f == attacks.up     ? slash_shapes::kUp
                                     : f == attacks.down   ? slash_shapes::kDown
                                                           : slash_shapes::kSlash;
        float swing = static_cast<float>(attackBox_.tick() - f->startup);
        drawSlashArc(shape, at, facing, swing, rc.settings.reducedMotion);
    }
}

}  // namespace ss
