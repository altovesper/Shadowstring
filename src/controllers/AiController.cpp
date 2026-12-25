#include "controllers/AiController.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "entities/Enemy.hpp"
#include "entities/Player.hpp"
#include "world/Tilemap.hpp"

namespace ss {
namespace {

// True when the ground continues one step ahead and no wall blocks it.
bool canStep(const Enemy& e, const Tilemap& tiles, float dir) {
    Rect box = e.bounds();
    float probeX = dir > 0.0f ? box.right() + 2.0f : box.left() - 2.0f;
    int tx = static_cast<int>(std::floor(probeX / Tilemap::kTile));
    int footRow = static_cast<int>(std::floor((box.bottom() + 1.0f) / Tilemap::kTile));
    int bodyRow = static_cast<int>(std::floor((box.bottom() - 4.0f) / Tilemap::kTile));
    return tiles.solid(tx, footRow) && !tiles.solid(tx, bodyRow);
}

}  // namespace

CommandList AiController::poll(const Actor& actor, const TickContext& ctx) {
    const auto& e = static_cast<const Enemy&>(actor);
    const EnemyTypeRow& type = e.archetype();
    CommandList out;
    if (!initialised_) {
        patrolDir_ = sign(e.facing);
        initialised_ = true;
    }
    if (cooldown_ > 0) --cooldown_;

    const Player* hero = ctx.player;
    float dx = 0.0f, dy = 0.0f;
    bool wasAggro = aggro_;
    if (hero != nullptr && !hero->dead()) {
        dx = hero->position().x - e.position().x;
        dy = hero->position().y - e.position().y;
        auto range = static_cast<float>(type.aggroRangePx);
        // Hysteresis: notice at the aggro range, give up at 1.6x.
        if (!aggro_ && std::fabs(dx) < range && std::fabs(dy) < 48.0f) aggro_ = true;
        if (aggro_ && (std::fabs(dx) > range * 1.6f || std::fabs(dy) > 96.0f)) aggro_ = false;
    } else {
        aggro_ = false;
    }

    float move = 0.0f;
    // Per-monster variety without randomness: the spawn position seeds how
    // long this one waits between swings and when it changes pace.
    auto seed = static_cast<std::uint32_t>(e.home().x * 7.0f + e.home().y * 13.0f);
    if (aggro_ && !wasAggro) noticeTicks_ = 16 + static_cast<int>(seed % 10);
    if (aggro_ && noticeTicks_ > 0) {
        // Stop and face the hero before giving chase.
        --noticeTicks_;
        out.push({Command::Kind::Move, (dx >= 0.0f ? 1.0f : -1.0f) * 0.001f});
    } else if (aggro_) {
        float dir = dx >= 0.0f ? 1.0f : -1.0f;
        auto reach = static_cast<float>(type.attackRangePx);
        if (retreatTicks_ > 0) {
            // Back off after a swing, still facing the hero.
            --retreatTicks_;
            if (canStep(e, ctx.tiles, -dir)) move = -dir * 0.55f;
            else retreatTicks_ = 0;
        } else if (cooldown_ > 0 && std::fabs(dx) < reach * 1.6f) {
            // Arm still cooling: pace in and out at the edge of reach.
            bool in = ((ctx.tick + seed) / 36) % 2 == 0;
            float want = in ? dir * 0.35f : -dir * 0.35f;
            if (canStep(e, ctx.tiles, want > 0.0f ? 1.0f : -1.0f)) move = want;
        } else if (std::fabs(dx) > reach * 0.7f && canStep(e, ctx.tiles, dir)) {
            move = dir;
        }
        if (std::fabs(dx) <= reach && std::fabs(dy) < 28.0f && cooldown_ == 0) {
            out.push({Command::Kind::Attack, 1.0f});
            cooldown_ = 70 + static_cast<int>(seed % 40);
            retreatTicks_ = 18 + static_cast<int>(seed % 12);
        }
        // Face the hero even when holding position or backing off.
        if (move == 0.0f || move * dir < 0.0f) out.push({Command::Kind::Move, dir * 0.001f});
    } else if (pauseTicks_ > 0) {
        --pauseTicks_;
    } else {
        float fromHome = e.position().x - e.home().x;
        bool pastBeat = (patrolDir_ > 0.0f && fromHome > e.patrolRange()) || (patrolDir_ < 0.0f && fromHome < -e.patrolRange());
        if (pastBeat || !canStep(e, ctx.tiles, patrolDir_)) {
            patrolDir_ = -patrolDir_;
            pauseTicks_ = 50;
        } else {
            move = patrolDir_ * 0.45f;
        }
    }
    if (move != 0.0f) out.push({Command::Kind::Move, move});
    else if (out.size() == 0 || !aggro_) out.push({Command::Kind::Move, 0.0f});
    out.push({Command::Kind::Look, aggro_ ? 1.0f : 0.0f});
    return out;
}

CommandList FlyerController::poll(const Actor& actor, const TickContext& ctx) {
    const auto& e = static_cast<const Enemy&>(actor);
    const EnemyTypeRow& type = e.archetype();
    CommandList out;
    time_ += ctx.dt;
    if (cooldown_ > 0) --cooldown_;
    const Player* hero = ctx.player;
    auto range = static_cast<float>(type.aggroRangePx);
    Vec2 d{};
    if (hero != nullptr && !hero->dead()) {
        d = hero->position() - e.position();
        if (!aggro_ && std::fabs(d.x) < range && std::fabs(d.y) < range * 0.8f) aggro_ = true;
        if (aggro_ && (std::fabs(d.x) > range * 1.7f || std::fabs(d.y) > range * 1.4f)) aggro_ = false;
    } else {
        aggro_ = false;
    }
    Vec2 target;
    if (aggro_) {
        // Keep to the side the hero is not facing, a little over head height.
        if (hero->facing == Facing::Right && d.x < -20.0f) side_ = -1.0f;
        if (hero->facing == Facing::Left && d.x > 20.0f) side_ = 1.0f;
        target = hero->position() + Vec2{side_ * 64.0f, -62.0f + std::sin(time_ * 2.6f) * 6.0f};
        // A swing aimed at it while close makes it jink up and away.
        bool facingIt = (hero->facing == Facing::Right) == (d.x < 0.0f);
        if (dodgeTicks_ == 0 && hero->state() == PlayerStateId::Attack && facingIt && std::fabs(d.x) < 70.0f &&
            std::fabs(d.y) < 80.0f)
            dodgeTicks_ = 26;
        if (dodgeTicks_ > 0) {
            --dodgeTicks_;
            target = e.position() + Vec2{(d.x >= 0.0f ? -1.0f : 1.0f) * 60.0f, -50.0f};
        }
        Vec2 to = hero->position() - e.position();
        bool lined = std::fabs(to.x) < static_cast<float>(type.attackRangePx) && to.y > 24.0f && to.y < 110.0f;
        if (lined && cooldown_ == 0) {
            out.push({Command::Kind::Attack, 1.0f});
            cooldown_ = 170;
        }
    } else {
        float patrol = e.patrolRange();
        target = e.home() + Vec2{std::sin(time_ * 0.7f) * patrol, -18.0f + std::sin(time_ * 1.9f) * 8.0f};
    }
    Vec2 to = target - e.position();
    auto axis = [](float v, float soft) { return std::clamp(v / soft, -1.0f, 1.0f); };
    float mx = axis(to.x, 40.0f), my = axis(to.y, 30.0f);
    // Face the hero while hunting, the drift direction otherwise.
    if (aggro_ && std::fabs(mx) < 0.05f) mx = d.x >= 0.0f ? 0.001f : -0.001f;
    out.push({Command::Kind::Move, mx});
    out.push({Command::Kind::Hover, my});
    out.push({Command::Kind::Look, aggro_ ? 1.0f : 0.0f});
    return out;
}

}  // namespace ss
