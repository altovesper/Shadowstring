#include "entities/Boss.hpp"

#include "entities/HexerHooks.hpp"

#include <cmath>

#include "combat/HitStop.hpp"
#include "core/EventBus.hpp"
#include "core/Palette.hpp"
#include "core/Random.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "entities/Player.hpp"
#include "fsm/BossStates.hpp"
#include "fx/Particles.hpp"
#include "raylib.h"
#include "render/SpriteShader.hpp"
#include "world/Tilemap.hpp"

namespace ss {
namespace {

constexpr int kSnapHitStop = 18;       // docs/FONDASI.md 7.4: string cut
constexpr float kSnapTrauma = 0.70f;
constexpr int kDefeatHitStop = 30;
constexpr float kDefeatTrauma = 0.80f;
constexpr float kBoltSpeed = 150.0f;
constexpr float kThornHalfWidth = 18.0f;
constexpr float kThornHeight = 46.0f;
constexpr float kBlinkDistance = 100.0f;
constexpr float kHangHeight = 64.0f;   // a dormant puppet hangs limp, feet off the floor
constexpr float kHoistHeight = 92.0f;  // how high the threads haul it for the drop

Color col(palette::Rgba c, float a = 1.0f) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * static_cast<float>(c.a))};
}

}  // namespace

BossMove bossMoveFor(const std::string& id) {
    auto ends = [&](const char* s) {
        std::string suffix(s);
        return id.size() >= suffix.size() && id.compare(id.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    if (ends("blink")) return BossMove::Blink;
    if (ends("volley")) return BossMove::Volley;
    if (ends("thorn_ring")) return BossMove::Thorns;
    if (ends("hoist")) return BossMove::Hoist;
    return BossMove::Sweep;
}

Boss::Boss(const BossRow& row, std::vector<BossPhase> phases, const AnimSet* anims, const SpawnRow& spawn)
    : Actor(Kind::Boss, Team::Enemy), row_(row), phases_(std::move(phases)) {
    body.collider = {-12.0f, -60.0f, 24.0f, 60.0f};
    hurtbox.local = {-15.0f, -80.0f, 30.0f, 78.0f};
    health = {row.maxHp, row.maxHp};
    animator.setSet(anims);
    facing = spawn.facing;
    teleport({spawn.x, spawn.y});
    floorY_ = spawn.y;
    installBossStates(fsm_);
    fsm_.start(*this, BossStateId::Dormant);
    hang_ = kHangHeight;
    strings_.reset(phases_.size(), hooks(), -28.0f);
}

std::array<Vec2, ShadowStrings::kMaxStrings> Boss::hooks() const {
    // Back of the shoulders, top of the hood and the staff hand of the
    // hooded figure, read from the art frame by frame
    // (tools/derive_boss_hooks.py), so the threads stay tied to the body
    // while the flame on the staff swings around.
    auto clip = static_cast<std::size_t>(animator.current());
    int frame = std::clamp(animator.frame(), 0, hexer_hooks::kMaxFrames - 1);
    if (clip >= hexer_hooks::kTable.size()) clip = 0;
    const auto& local = hexer_hooks::kTable[clip][static_cast<std::size_t>(frame)];
    std::array<Vec2, ShadowStrings::kMaxStrings> out{};
    float dir = sign(facing);
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = position_ + Vec2{local[i].x * dir, local[i].y - hang_};
    return out;
}

void Boss::engage(bool firstMeeting) {
    if (engaged()) return;
    introLength_ = firstMeeting ? row_.introTicks : 120;
    fsm_.change(*this, BossStateId::Intro);
}

void Boss::facePlayer() {
    if (ctx_ == nullptr || ctx_->player == nullptr) return;
    facing = ctx_->player->position().x >= position_.x ? Facing::Right : Facing::Left;
}

float Boss::distanceToPlayer() const {
    if (ctx_ == nullptr || ctx_->player == nullptr) return 9999.0f;
    return ctx_->player->position().x - position_.x;
}

void Boss::applyGravity() {
    body.velocity.y = std::min(body.velocity.y + tuning::move::kGravityDown * ctx_->dt, tuning::move::kMaxFall);
}

void Boss::walkToward(float targetX, float speed) {
    float dir = targetX > position_.x ? 1.0f : -1.0f;
    body.velocity.x = approach(body.velocity.x, dir * speed, 300.0f * ctx_->dt);
}

bool Boss::vulnerable() const {
    BossStateId s = fsm_.current();
    if (s == BossStateId::Dormant || s == BossStateId::Intro || s == BossStateId::Defeated) return false;
    return fade_ > 0.5f && hurtbox.vulnerable();
}

bool Boss::harmfulOnContact() const {
    BossStateId s = fsm_.current();
    // Hauled up on its threads it is overhead, not in the hero's way.
    if (hang_ > 12.0f) return false;
    return (s == BossStateId::Idle || s == BossStateId::Attack) && fade_ > 0.5f;
}

bool Boss::pickAttack() {
    // Weighted pick among the attacks that fit the range, have cooled down
    // and have not hit their repeat limit. If the hero has found a spot that
    // fits nothing (pinned to a wall, just inside a minimum range), relax
    // the repeat limit, then the range, so the fight never stalls.
    const BossPhase& ph = phase();
    float d = std::fabs(distanceToPlayer());
    std::array<int, 8> weights{};
    for (int pass = 0; pass < 3; ++pass) {
        int total = 0;
        for (std::size_t i = 0; i < ph.attacks.size() && i < weights.size(); ++i) {
            const BossAttackRow& u = *ph.attacks[i].use;
            bool inRange = pass >= 2 || (d >= static_cast<float>(u.minRangePx) && d <= static_cast<float>(u.maxRangePx));
            bool cooled = cooldowns_[i] <= 0;
            bool repeatOk = pass >= 1 || !(static_cast<int>(i) == lastAttack_ && repeatCount_ >= u.maxRepeat);
            weights[i] = inRange && cooled && repeatOk ? u.weight : 0;
            total += weights[i];
        }
        if (total == 0) continue;
        int roll = static_cast<int>(ctx_->rng.next() % static_cast<std::uint32_t>(total));
        for (std::size_t i = 0; i < ph.attacks.size(); ++i) {
            if (roll < weights[i]) {
                beginAttack(static_cast<int>(i));
                return true;
            }
            roll -= weights[i];
        }
    }
    return false;
}

void Boss::beginAttack(int index) {
    const BossAttackDef& a = phase().attacks[static_cast<std::size_t>(index)];
    attack_ = &a;
    attackTick_ = 0;
    ++attacksStarted_;
    repeatCount_ = index == lastAttack_ ? repeatCount_ + 1 : 1;
    lastAttack_ = index;
    cooldowns_[static_cast<std::size_t>(index)] = a.use->cooldownTicks;
    struck_.clear();
    blinked_ = false;
    facePlayer();
    flashTicks = 2;  // the 2 tick flash every telegraph opens with
    const FrameData& f = *a.frames;
    switch (a.move) {
        case BossMove::Sweep:
            animator.playSynced(AnimId::Attack1, a.startup, f.active, a.recover, 3, 4);
            break;
        case BossMove::Volley:
            animator.playSynced(AnimId::Attack2, a.startup, f.active, a.recover, 4, 3);
            break;
        case BossMove::Thorns:
            animator.playSynced(AnimId::Attack2, a.startup, f.active, a.recover, 4, 3);
            layThorns();
            break;
        case BossMove::Hoist:
            animator.play(AnimId::Fall, true);
            hoistTargetX_ = ctx_->player != nullptr ? ctx_->player->position().x : position_.x;
            hoistTargetX_ = std::clamp(hoistTargetX_, arenaLeft_ + 24.0f, arenaRight_ - 24.0f);
            hoistFromX_ = position_.x;
            break;
        case BossMove::Blink: {
            animator.play(AnimId::Idle, true);
            float hero = ctx_->player != nullptr ? ctx_->player->position().x : position_.x;
            // Land on the far side of the hero, where there is room.
            float side = hero - position_.x >= 0.0f ? 1.0f : -1.0f;
            float x = hero + side * kBlinkDistance;
            if (x < arenaLeft_ + 16.0f || x > arenaRight_ - 16.0f) x = hero - side * kBlinkDistance;
            blinkTargetX_ = std::clamp(x, arenaLeft_ + 16.0f, arenaRight_ - 16.0f);
            break;
        }
    }
}

void Boss::layThorns() {
    float hero = ctx_->player != nullptr ? ctx_->player->position().x : position_.x;
    std::array<float, kMaxThorns> xs{hero, hero - 104.0f, hero + 104.0f};
    for (std::size_t i = 0; i < kMaxThorns; ++i) {
        thorns_[i].x = std::clamp(xs[i], arenaLeft_ + kThornHalfWidth, arenaRight_ - kThornHalfWidth);
        thorns_[i].armed = true;
    }
}

void Boss::spawnBolts() {
    // Three bolts in phase 2, five in phase 3, fanned around the hero's chest.
    int count = phase_ >= 2 ? 5 : 3;
    int step = attack_->frames->active / count;
    int k = attackTick_ - attack_->startup;
    if (step <= 0 || k % step != 0 || k / step >= count) return;
    int idx = k / step;
    Vec2 from = position_ + Vec2{sign(facing) * 26.0f, -72.0f};
    Vec2 to = ctx_->player != nullptr ? ctx_->player->position() + Vec2{0.0f, -22.0f} : from + Vec2{sign(facing), 0.0f};
    float spread = (static_cast<float>(idx) - static_cast<float>(count - 1) * 0.5f) * 0.12f;
    float angle = std::atan2(to.y - from.y, to.x - from.x) + spread;
    float speed = kBoltSpeed * phase().row->speedScale;
    for (Bolt& b : bolts_) {
        if (b.live) continue;
        b = Bolt{true, from, from, {std::cos(angle) * speed, std::sin(angle) * speed}, 0, -1};
        ctx_->particles.dust(from, 0.0f, ctx_->rng, 3);
        break;
    }
}

void Boss::tickAttack() {
    if (attack_ == nullptr) return;
    const BossAttackDef& a = *attack_;
    int t = attackTick_;
    switch (a.move) {
        case BossMove::Sweep:
            body.velocity.x = approach(body.velocity.x, 0.0f, 500.0f * ctx_->dt);
            // A short lunge as the blade comes round.
            if (t == a.startup) body.velocity.x = sign(facing) * 120.0f;
            break;
        case BossMove::Blink: {
            body.velocity.x = 0.0f;
            float out = std::clamp(static_cast<float>(t) / (static_cast<float>(a.startup) * 0.6f), 0.0f, 1.0f);
            if (t < a.startup) {
                fade_ = 1.0f - out;
                if (t % 6 == 0 && fade_ > 0.2f) ctx_->particles.dust(position_ + Vec2{0.0f, -30.0f}, 0.0f, ctx_->rng, 2);
            } else if (!blinked_) {
                blinked_ = true;
                teleport({blinkTargetX_, position_.y});
                facePlayer();
                fade_ = 1.0f;
                ctx_->particles.smokePuff(position_ + Vec2{0.0f, -20.0f}, facing == Facing::Left);
                ctx_->particles.dust(position_, 0.0f, ctx_->rng, 10);
            }
            break;
        }
        case BossMove::Volley:
            body.velocity.x = approach(body.velocity.x, 0.0f, 500.0f * ctx_->dt);
            if (t >= a.startup && t < a.activeEnd()) spawnBolts();
            break;
        case BossMove::Thorns:
            body.velocity.x = approach(body.velocity.x, 0.0f, 500.0f * ctx_->dt);
            if (t == a.startup) ctx_->bus.publish(HitEvent{id(), id(), position_, 0, false, false, 0.25f});
            break;
        case BossMove::Hoist: {
            body.velocity.x = 0.0f;
            // Up and across for most of the wind-up, a held beat over the
            // hero's last spot, then a drop of four ticks.
            float rise = std::clamp(static_cast<float>(t) / (static_cast<float>(a.startup) * 0.55f), 0.0f, 1.0f);
            float ease = rise * rise * (3.0f - 2.0f * rise);
            if (t < a.startup) {
                hang_ = kHoistHeight * ease;
                teleport({lerp(hoistFromX_, hoistTargetX_, ease), position_.y});
                if (t == 1) ctx_->bus.publish(WorldCue{WorldCue::Kind::StringStrain, position_ + Vec2{0.0f, -90.0f}});
            } else {
                int fall = t - a.startup;
                hang_ = std::max(0.0f, kHoistHeight * (1.0f - static_cast<float>(fall) / 4.0f));
                if (fall == 4) {
                    animator.play(AnimId::Idle, true);
                    ctx_->particles.dust(position_, 0.0f, ctx_->rng, 18);
                    ctx_->particles.smokePuff(position_ + Vec2{-14.0f, -6.0f}, true);
                    ctx_->particles.smokePuff(position_ + Vec2{14.0f, -6.0f}, false);
                    ctx_->bus.publish(HitEvent{id(), id(), position_, 0, false, false, 0.45f});
                }
            }
            break;
        }
    }
    if (++attackTick_ >= a.total()) endAttack();
}

void Boss::endAttack() {
    attack_ = nullptr;
    attackTick_ = 0;
    fade_ = 1.0f;
    for (Thorn& th : thorns_) th.armed = false;
}

std::size_t Boss::hazards(std::array<BossHazard, kMaxHazards>& out) const {
    std::size_t n = 0;
    for (std::size_t i = 0; i < bolts_.size(); ++i) {
        const Bolt& b = bolts_[i];
        if (!b.live || b.burst >= 0) continue;
        out[n++] = {{b.pos.x - 5.0f, b.pos.y - 5.0f, 10.0f, 10.0f}, 1, static_cast<int>(i)};
    }
    if (attack_ == nullptr) return n;
    const BossAttackDef& a = *attack_;
    int t = attackTick_;
    if (a.move == BossMove::Thorns) {
        // Thorns grow for 4 ticks, stand, then sink over the last 6.
        if (t >= a.startup + 2 && t < a.activeEnd())
            for (const Thorn& th : thorns_)
                if (th.armed) out[n++] = {{th.x - kThornHalfWidth, floorY_ - kThornHeight, kThornHalfWidth * 2.0f, kThornHeight}, 1, -1};
        return n;
    }
    // Frame-data boxes, shifted by the phase's shorter wind-up.
    int shift = a.frames->startup - a.startup;
    for (const HitboxWindow& w : a.frames->boxes) {
        if (t + shift < w.fromTick || t + shift >= w.toTick || n >= out.size()) continue;
        out[n++] = {orient(w.local, facing).translated(position_), a.frames->damage, -1};
    }
    return n;
}

void Boss::burstBolt(int index, TickContext& ctx) {
    if (index < 0 || static_cast<std::size_t>(index) >= bolts_.size()) return;
    Bolt& b = bolts_[static_cast<std::size_t>(index)];
    if (b.burst < 0) {
        b.burst = 0;
        ctx.particles.hitSpark(b.pos, b.vel.x >= 0.0f ? 1.0f : -1.0f, ctx.rng);
    }
}

void Boss::tickBolts(TickContext& ctx) {
    for (Bolt& b : bolts_) {
        if (!b.live) continue;
        b.prev = b.pos;
        if (b.burst >= 0) {
            if (++b.burst > 18) b.live = false;
            continue;
        }
        b.pos += b.vel * ctx.dt;
        ++b.age;
        int tx = static_cast<int>(std::floor(b.pos.x / Tilemap::kTile));
        int ty = static_cast<int>(std::floor(b.pos.y / Tilemap::kTile));
        if (ctx.tiles.solid(tx, ty) || b.age > 480) burstBolt(static_cast<int>(&b - bolts_.data()), ctx);
    }
}

std::size_t Boss::phaseForHealth() const {
    std::size_t p = 0;
    for (std::size_t i = 1; i < phases_.size(); ++i)
        if (health.current * 100 <= phases_[i].row->hpThresholdPct * health.max) p = i;
    return p;
}

void Boss::advancePhase(TickContext& ctx) {
    // The thread of the phase that just ended snaps.
    Vec2 snap = strings_.cut(phase_);
    ++phase_;
    if (attack_ != nullptr) endAttack();
    staggerTicks_ = phase().row->staggerTicks;
    std::fill(cooldowns_.begin(), cooldowns_.end(), 0);
    cooldowns_.assign(phase().attacks.size(), 0);
    lastAttack_ = -1;
    repeatCount_ = 0;
    ctx.hitStop.request(kSnapHitStop);
    ctx.bus.publish(BossPhaseChanged{static_cast<int>(phase_) + 1, position_ + Vec2{0.0f, -70.0f}});
    ctx.bus.publish(HitEvent{id(), id(), position_, 0, false, false, kSnapTrauma});
    // Sparks where the thread parts, embers off the boss as it reels.
    ctx.particles.hitSpark(snap, sign(facing), ctx.rng);
    for (int i = 0; i < 10; ++i) ctx.particles.flame(snap + Vec2{ctx.rng.range(-4.0f, 4.0f), ctx.rng.range(-4.0f, 4.0f)}, ctx.rng);
    for (int i = 0; i < 8; ++i) ctx.particles.flame(position_ + Vec2{ctx.rng.range(-14.0f, 14.0f), -60.0f}, ctx.rng);
    fsm_.change(*this, BossStateId::Stagger);
}

void Boss::onHit(const HitInfo&, TickContext& ctx) {
    flashTicks = tuning::combat::kFlashTicks;
    if (health.dead()) {
        for (std::size_t i = 0; i < strings_.count(); ++i) {
            Vec2 snap = strings_.cut(i);
            ctx.particles.hitSpark(snap, sign(facing), ctx.rng);
        }
        if (attack_ != nullptr) endAttack();
        for (Bolt& b : bolts_)
            if (b.live) burstBolt(static_cast<int>(&b - bolts_.data()), ctx);
        ctx.hitStop.request(kDefeatHitStop);
        ctx.bus.publish(HitEvent{id(), id(), position_, 0, false, false, kDefeatTrauma});
        ctx.bus.publish(BossDefeated{position_});
        fsm_.change(*this, BossStateId::Defeated);
        return;
    }
    if (fsm_.current() == BossStateId::Stagger && phase_ + 1 < phases_.size()) {
        // Free hits while reeling cannot skip the next phase's string.
        int floorHp = phases_[phase_ + 1].row->hpThresholdPct * health.max / 100 + 1;
        health.current = std::max(health.current, floorHp);
    }
    if (phaseForHealth() > phase_) advancePhase(ctx);
}

void Boss::devEndPhase(TickContext& ctx) {
    BossStateId st = fsm_.current();
    if (st == BossStateId::Dormant || st == BossStateId::Intro || st == BossStateId::Defeated) return;
    if (attack_ != nullptr) {
        if (attack_->move == BossMove::Blink && !blinked_) teleport({blinkTargetX_, position_.y});
        endAttack();
    }
    int target = phase_ + 1 < phases_.size() ? phases_[phase_ + 1].row->hpThresholdPct * health.max / 100 : 0;
    int damage = std::max(1, health.current - target);
    hurtbox.invulnerableTicks = 0;
    if (fsm_.current() == BossStateId::Stagger) fsm_.change(*this, BossStateId::Idle);
    takeHit({EntityId{1}, damage, 0.0f, 0.0f, position_ + Vec2{0.0f, -40.0f}}, ctx);
}

void Boss::act(TickContext& ctx) {
    ctx_ = &ctx;
    if (cooldowns_.size() != phase().attacks.size()) cooldowns_.assign(phase().attacks.size(), 0);
    for (int& c : cooldowns_)
        if (c > 0) --c;
    arenaLeft_ = 24.0f;
    arenaRight_ = ctx.tiles.pixelWidth() - 24.0f;
    fsm_.tick(*this);
}

void Boss::move(TickContext& ctx) {
    ctx_ = &ctx;
    body.integrate(position_, ctx.tiles, ctx.dt);
    position_.x = std::clamp(position_.x, arenaLeft_, arenaRight_);
    tickBolts(ctx);
}

void Boss::settle(TickContext& ctx) {
    ctx_ = &ctx;
    time_ += ctx.dt;
    if (flashTicks > 0) --flashTicks;
    if (hurtbox.invulnerableTicks > 0) --hurtbox.invulnerableTicks;
    animator.advance();
    if (fsm_.current() == BossStateId::Dormant) {
        hang_ = kHangHeight + std::sin(time_ * 1.3f) * 2.0f;
    } else if (fsm_.current() == BossStateId::Intro) {
        // Lowered on its threads while the name card shows; it lands with a puff.
        int t = fsm_.ticksInState() - 10;
        float k = std::clamp(static_cast<float>(t) / static_cast<float>(lowerTicks()), 0.0f, 1.0f);
        float before = hang_;
        hang_ = kHangHeight * (1.0f - k * k * (3.0f - 2.0f * k));
        if (before > 0.5f && hang_ <= 0.5f) ctx.particles.dust(position_, 0.0f, ctx.rng, 12);
    } else if (attack_ == nullptr || attack_->move != BossMove::Hoist) {
        hang_ = 0.0f;
    }
    strings_.setOpacity(std::max(fade_, 0.25f));
    strings_.tick(ctx.dt, hooks(), time_);
    // Embers rise off the body as it falls still.
    if (fsm_.current() == BossStateId::Defeated && deathTicks_ > 40 && deathTicks_ < 160 && ctx.tick % 5 == 0)
        ctx.particles.flame(position_ + Vec2{ctx.rng.range(-20.0f, 20.0f), -6.0f}, ctx.rng);
    ctx_ = nullptr;
}

void Boss::drawBackground(RenderContext& rc) const {
    if (attack_ == nullptr || attack_->frames->telegraph != Telegraph::ShadowGrow) return;
    int t = attackTick_;
    if (t >= attack_->activeEnd()) return;
    // The boss's shadow swells on the backdrop as the blow is wound up.
    float k = std::clamp(static_cast<float>(t) / static_cast<float>(attack_->startup), 0.0f, 1.0f);
    const AnimClip* c = animator.clip();
    if (c == nullptr || c->texture == nullptr) return;
    Vec2 at = renderPosition(rc.alpha) - rc.origin;
    Rect src = animator.sourceRect();
    float dir = sign(facing);
    Rectangle s{src.x, src.y, dir > 0.0f ? src.w : -src.w, src.h};
    float pivotX = dir > 0.0f ? c->pivot.x : src.w - c->pivot.x;
    // Whole-number scale only: the shadow rises and darkens rather than stretching.
    Rectangle d{roundPx(at.x - pivotX * 2.0f), roundPx(at.y - c->pivot.y * 2.0f + 30.0f - 26.0f * k), src.w * 2.0f, src.h * 2.0f};
    rc.shader.apply({.mix = 1.0f, .mixColor = palette::Ink});
    DrawTexturePro(*c->texture, s, d, {0.0f, 0.0f}, 0.0f, Color{255, 255, 255, static_cast<unsigned char>(110.0f * k)});
    rc.shader.reset();
}

void Boss::draw(RenderContext& rc) const {
    Vec2 at = renderPosition(rc.alpha) - rc.origin - Vec2{0.0f, roundPx(hang_)};
    float alpha = fade_;
    if (fsm_.current() == BossStateId::Defeated)
        alpha = 1.0f - std::clamp(static_cast<float>(deathTicks_ - 150) / 60.0f, 0.0f, 0.7f);
    auto a8 = static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    // Ink rim keeps the figure readable against fog, as with the monsters.
    if (alpha > 0.6f) {
        rc.shader.apply({.mix = 1.0f, .mixColor = palette::Ink});
        for (Vec2 o : {Vec2{1.0f, 0.0f}, Vec2{0.0f, 1.0f}}) animator.draw(at + o, facing, a8);
        // Moonlight catches the top-left edge, as on the hero, so the dark
        // robe separates from the trunks behind it.
        rc.shader.apply({.mix = 1.0f, .mixColor = {0xB8, 0xC4, 0xDC, 0xFF}});
        animator.draw(at + Vec2{-1.0f, 0.0f}, facing, static_cast<std::uint8_t>(static_cast<float>(a8) * 0.45f));
        animator.draw(at + Vec2{0.0f, -1.0f}, facing, static_cast<std::uint8_t>(static_cast<float>(a8) * 0.35f));
    }
    SpriteFx fx{.palette = true, .paletteGain = 1.9f};
    if (hang_ > 0.5f) {
        // Still a limp puppet: sunk in shadow until it touches the floor.
        fx.mix = 0.55f * std::clamp(hang_ / kHangHeight, 0.0f, 1.0f);
        fx.mixColor = palette::Ink;
    } else if (fsm_.current() == BossStateId::Defeated) {
        fx.mix = std::clamp(static_cast<float>(deathTicks_ - 40) / 80.0f, 0.0f, 0.85f);
        fx.mixColor = palette::Ink;
    } else if (flashTicks > 0) {
        fx.mix = rc.settings.reducedMotion ? 0.6f : 0.9f;
        fx.mixColor = attack_ != nullptr && attackTick_ < 3 ? palette::Ember : palette::Bone;
    } else if (attack_ != nullptr && attackTick_ < attack_->startup) {
        // A slow ember glow builds through the wind-up.
        float k = static_cast<float>(attackTick_) / static_cast<float>(attack_->startup);
        fx.mix = 0.15f + 0.35f * k * k;
        fx.mixColor = palette::Ember;
    }
    rc.shader.apply(fx);
    animator.draw(at, facing, a8);
    rc.shader.reset();
    // The threads are simulated at the tick position; shift them by the
    // same interpolation as the sprite so the knots stay on the body.
    strings_.draw(rc.origin + (position_ - renderPosition(rc.alpha)));
}

void Boss::drawEffects(RenderContext& rc) const {
    Vec2 o = rc.origin;
    // Blink: a crimson mark where the boss will reappear, for the whole wind-up.
    if (attack_ != nullptr && attack_->move == BossMove::Blink && attackTick_ < attack_->startup) {
        float k = static_cast<float>(attackTick_) / static_cast<float>(attack_->startup);
        int x = static_cast<int>(roundPx(blinkTargetX_ - o.x));
        int y = static_cast<int>(roundPx(floorY_ - o.y));
        int w = 10 + static_cast<int>(18.0f * k);
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangle(x - w, y - 1, w * 2, 1, col(palette::Crimson, 0.5f + 0.5f * k));
        DrawRectangle(x - w / 2, y - 2, w, 1, col(palette::CrimsonHi, 0.4f + 0.6f * k));
        for (int i = 0; i < 3; ++i) {
            int h = 4 + static_cast<int>(14.0f * k) - i * 3;
            DrawRectangle(x - 8 + i * 8, y - 2 - h, 1, h, col(palette::Crimson, 0.35f * k));
        }
        EndBlendMode();
    }
    // Hoist: a shadow pools on the floor under the puppet and darkens as it
    // hangs, so the drop point is always readable.
    if (attack_ != nullptr && attack_->move == BossMove::Hoist && attackTick_ < attack_->startup + 4) {
        float k = std::clamp(hang_ / kHoistHeight, 0.0f, 1.0f);
        int x = static_cast<int>(roundPx(position_.x - o.x));
        int y = static_cast<int>(roundPx(floorY_ - o.y));
        int w = 14 + static_cast<int>(16.0f * k);
        DrawRectangle(x - w, y - 2, w * 2, 2, col(palette::Ink, 0.35f + 0.45f * k));
        DrawRectangle(x - w / 2, y - 3, w, 1, col(palette::Ink, 0.3f + 0.4f * k));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangle(x - w, y - 1, w * 2, 1, col(palette::Crimson, 0.25f + 0.5f * k));
        EndBlendMode();
    }
    // Thorns: the floor glows where they will break through, then they do.
    if (attack_ != nullptr && attack_->move == BossMove::Thorns) {
        int t = attackTick_;
        const BossAttackDef& a = *attack_;
        for (const Thorn& th : thorns_) {
            if (!th.armed) continue;
            int x = static_cast<int>(roundPx(th.x - o.x));
            int y = static_cast<int>(roundPx(floorY_ - o.y));
            auto hw = static_cast<int>(kThornHalfWidth);
            if (t < a.startup) {
                float k = static_cast<float>(t) / static_cast<float>(a.startup);
                float pulse = 0.75f + 0.25f * std::sin(static_cast<float>(t) * 0.5f);
                BeginBlendMode(BLEND_ADDITIVE);
                DrawRectangle(x - hw, y - 2, hw * 2, 2, col(palette::Crimson, (0.35f + 0.65f * k) * pulse));
                DrawRectangleGradientV(x - hw, y - 2 - static_cast<int>(16.0f * k), hw * 2, static_cast<int>(16.0f * k),
                                       col(palette::Crimson, 0.0f), col(palette::Crimson, 0.4f * k * pulse));
                // Cracks spread through the glow as it ripens.
                for (int c = 0; c < 5; ++c) {
                    int cx = x - hw + 3 + c * 7;
                    int ch = static_cast<int>(k * static_cast<float>(2 + (c * 3) % 5));
                    DrawRectangle(cx, y - 2 - ch, 1, ch, col(palette::Ember, 0.6f * k));
                }
                EndBlendMode();
            } else if (t < a.activeEnd()) {
                int u = t - a.startup;
                float grow = std::clamp(static_cast<float>(u) / 4.0f, 0.0f, 1.0f);
                float sink = std::clamp(static_cast<float>(a.activeEnd() - t) / 6.0f, 0.0f, 1.0f);
                float h = kThornHeight * grow * sink;
                for (int s = 0; s < 6; ++s) {
                    float sx = static_cast<float>(x - hw) + 3.0f + static_cast<float>(s) * 6.0f;
                    float sh = h * (0.55f + 0.45f * static_cast<float>((s * 37) % 5) / 4.0f);
                    Vector2 base1{sx - 3.0f, static_cast<float>(y)}, base2{sx + 3.0f, static_cast<float>(y)}, tip{sx, static_cast<float>(y) - sh};
                    DrawTriangle(base2, tip, base1, col(palette::Crimson));
                    DrawLineV({sx, static_cast<float>(y) - 1.0f}, tip, col(palette::CrimsonHi, 0.8f));
                }
            }
        }
    }
    // Bolts: crimson-washed sparks from the Evil Wizard 3 projectile strip.
    for (const Bolt& b : bolts_) {
        if (!b.live) continue;
        Vec2 p = lerp(b.prev, b.pos, rc.alpha) - o;
        if (b.burst >= 0) {
            float k = static_cast<float>(b.burst) / 18.0f;
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleV({roundPx(p.x), roundPx(p.y)}, 3.0f + 8.0f * k, col(palette::Crimson, 0.6f * (1.0f - k)));
            EndBlendMode();
            continue;
        }
        if (boltSheet_ != nullptr) {
            int frame = (b.age / 5) % 4;
            float ang = std::atan2(b.vel.y, b.vel.x) * 57.2958f;
            Rectangle src{static_cast<float>(frame * 50), 0.0f, 50.0f, 50.0f};
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleV({roundPx(p.x), roundPx(p.y)}, 7.0f, col(palette::Crimson, 0.35f));
            EndBlendMode();
            // The Evil Wizard 3 bolt is violet; only its shape is kept, recoloured
            // to the string crimson so the boss's magic and threads read as one.
            rc.shader.apply({.mix = 1.0f, .mixColor = palette::Crimson});
            // The strip faces right with its head at (30, 25); rotate about the head.
            DrawTexturePro(*boltSheet_, src, {roundPx(p.x), roundPx(p.y), 50.0f, 50.0f}, {30.0f, 25.0f}, ang, WHITE);
            rc.shader.reset();
            BeginBlendMode(BLEND_ADDITIVE);
            DrawRectangle(static_cast<int>(roundPx(p.x)) - 1, static_cast<int>(roundPx(p.y)) - 1, 3, 3, col(palette::CrimsonHi, 0.9f));
            DrawRectangle(static_cast<int>(roundPx(p.x)), static_cast<int>(roundPx(p.y)), 1, 1, col(palette::Lamp));
            EndBlendMode();
        } else {
            DrawRectangle(static_cast<int>(p.x) - 2, static_cast<int>(p.y) - 2, 4, 4, col(palette::CrimsonHi));
        }
    }
}

}  // namespace ss
