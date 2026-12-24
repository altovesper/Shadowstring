#include "entities/Enemy.hpp"

#include <cmath>

#include "core/EventBus.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "entities/Player.hpp"
#include "fsm/EnemyStates.hpp"
#include "fx/Particles.hpp"
#include "render/SpriteShader.hpp"

namespace ss {

namespace cb = tuning::combat;

Enemy::Enemy(const EnemyTypeRow& archetype, const FrameData* attack, const AnimSet* anims, const SpawnRow& spawn)
    : Actor(Kind::Enemy, Team::Enemy), attack_(attack), archetype_(archetype) {
    body.collider = archetype.body;
    hurtbox.local = archetype.hurtbox;
    health = {archetype.maxHp, archetype.maxHp};
    animator.setSet(anims);
    facing = spawn.facing;
    home_ = {spawn.x, spawn.y};
    patrolPx_ = static_cast<float>(spawn.patrolPx.value_or(48));
    teleport(home_);
    installEnemyStates(fsm_);
    fsm_.start(*this, EnemyStateId::Patrol);
}

void Enemy::apply(const Command& cmd) {
    switch (cmd.kind) {
        case Command::Kind::Move: intent_.moveX = cmd.value; break;
        case Command::Kind::Hover: intent_.moveY = cmd.value; break;
        case Command::Kind::Look: intent_.hasTarget = cmd.value > 0.5f; break;
        case Command::Kind::Attack: intent_.attack = attack_ != nullptr; break;
        default: break;
    }
}

bool Enemy::harmfulOnContact() const {
    return archetype_.contactDamage > 0 && fsm_.current() != EnemyStateId::Dead &&
           fsm_.current() != EnemyStateId::Hurt;
}

void Enemy::act(TickContext& ctx) {
    ctx_ = &ctx;
    fsm_.tick(*this);
}

void Enemy::move(TickContext& ctx) {
    ctx_ = &ctx;
    // Knockback decays linearly over 10 ticks (docs/FONDASI.md 7.4).
    if (knockTicks_ > 0) {
        body.velocity.x = knockVx_ * static_cast<float>(knockTicks_) / static_cast<float>(cb::kKnockDecayTicks);
        --knockTicks_;
    }
    body.integrate(position_, ctx.tiles, ctx.dt);
}

void Enemy::settle(TickContext& ctx) {
    ctx_ = &ctx;
    if (flashTicks > 0) --flashTicks;
    if (telegraphTicks_ > 0) --telegraphTicks_;
    if (hurtbox.invulnerableTicks > 0) --hurtbox.invulnerableTicks;
    attackBox_.advance();
    animator.advance();
    ctx_ = nullptr;
}

void Enemy::walk(float speedScale) {
    if (flyer()) {
        // Flyers steer on both axes with a soft, floaty acceleration.
        float sx = intent_.moveX * archetype_.moveSpeed, sy = intent_.moveY * archetype_.moveSpeed * 0.8f;
        body.velocity.x = approach(body.velocity.x, sx, 260.0f * ctx_->dt);
        body.velocity.y = approach(body.velocity.y, sy, 260.0f * ctx_->dt);
        if (std::fabs(intent_.moveX) > 0.0005f) facing = intent_.moveX > 0.0f ? Facing::Right : Facing::Left;
        return;
    }
    float target = intent_.moveX == 0.0f ? 0.0f : (intent_.moveX > 0.0f ? 1.0f : -1.0f) * archetype_.moveSpeed * speedScale;
    body.velocity.x = approach(body.velocity.x, target, 700.0f * ctx_->dt);
    if (std::fabs(intent_.moveX) > 0.01f) facing = intent_.moveX > 0.0f ? Facing::Right : Facing::Left;
}

void Enemy::applyGravity() {
    if (flyer() && fsm_.current() != EnemyStateId::Dead) {
        // Wings: no gravity, and drift settles unless the state steers.
        if (fsm_.current() != EnemyStateId::Strike) body.velocity.y = approach(body.velocity.y, 0.0f, 320.0f * ctx_->dt);
        return;
    }
    body.velocity.y = std::min(body.velocity.y + tuning::move::kGravityDown * ctx_->dt, tuning::move::kMaxFall);
}

void Enemy::startDive() {
    Vec2 from = position_ + Vec2{0.0f, -14.0f};
    Vec2 to = ctx_ != nullptr && ctx_->player != nullptr ? ctx_->player->position() + Vec2{0.0f, -16.0f} : from + Vec2{0.0f, 40.0f};
    Vec2 d = to - from;
    float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 1.0f) d = {0.0f, 1.0f}, len = 1.0f;
    float speed = archetype_.moveSpeed * 3.6f;
    body.velocity = {d.x / len * speed, d.y / len * speed};
}

void Enemy::facePlayer() {
    if (ctx_ == nullptr || ctx_->player == nullptr) return;
    facing = ctx_->player->position().x >= position_.x ? Facing::Right : Facing::Left;
}

void Enemy::finishDeath() {
    Vec2 c = body.worldBox(position_).center();
    ctx_->particles.deathBurst(c, ctx_->rng);
    alive_ = false;
}

void Enemy::onHit(const HitInfo& hit, TickContext& ctx) {
    flashTicks = cb::kFlashTicks;
    float resist = archetype_.knockbackResist;
    knockVx_ = hit.knockbackX * (1.0f - resist);
    knockTicks_ = cb::kKnockDecayTicks;
    if (health.dead()) {
        fsm_.change(*this, EnemyStateId::Dead);
        ctx.particles.shards(hit.point, std::max(3, archetype_.shardDrop), ctx.rng);
        ctx.bus.publish(DeathEvent{id(), position_, archetype_.shardDrop, false});
        return;
    }
    // Heavy monsters keep swinging through a hit once the blade is out.
    bool armored = resist >= 0.5f && fsm_.current() == EnemyStateId::Strike;
    if (!armored) fsm_.change(*this, EnemyStateId::Hurt);
}

void Enemy::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    // Monsters map brighter than the floor so they always read against it.
    SpriteFx fx{.palette = true, .paletteGain = 1.8f};
    std::uint8_t alpha = 255;
    if (fsm_.current() == EnemyStateId::Dead) {
        // Fade to an ink silhouette, then out.
        float t = std::clamp(static_cast<float>(deathTicks_ - 20) / 40.0f, 0.0f, 1.0f);
        fx.mix = t;
        fx.mixColor = palette::Ink;
        alpha = static_cast<std::uint8_t>(255.0f * (1.0f - std::max(0.0f, (static_cast<float>(deathTicks_) - 50.0f) / 20.0f)));
    } else if (flashTicks > 0) {
        fx.mix = rc.settings.reducedMotion ? 0.6f : 1.0f;
        fx.mixColor = palette::Bone;
    } else if (telegraphTicks_ > 0) {
        fx.mix = 0.75f;
        fx.mixColor = palette::Ember;
    }
    // A 1 px ink rim keeps mapped monsters readable against pale fog and
    // dark foliage alike.
    if (alpha > 200) {
        rc.shader.apply({.mix = 1.0f, .mixColor = palette::Ink});
        for (Vec2 o : {Vec2{-1.0f, 0.0f}, Vec2{1.0f, 0.0f}, Vec2{0.0f, -1.0f}, Vec2{0.0f, 1.0f}})
            animator.draw(at + o, facing, alpha);
    }
    rc.shader.apply(fx);
    animator.draw(at, facing, alpha);
    rc.shader.reset();
}

}  // namespace ss
