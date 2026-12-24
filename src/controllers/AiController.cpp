#include "controllers/AiController.hpp"

#include <cmath>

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
    if (aggro_) {
        float dir = dx >= 0.0f ? 1.0f : -1.0f;
        auto reach = static_cast<float>(type.attackRangePx);
        if (std::fabs(dx) > reach * 0.7f && canStep(e, ctx.tiles, dir)) move = dir;
        if (std::fabs(dx) <= reach && std::fabs(dy) < 28.0f && cooldown_ == 0) {
            out.push({Command::Kind::Attack, 1.0f});
            cooldown_ = 90;
        }
        // Face the hero even when holding position at the edge of reach.
        if (move == 0.0f) out.push({Command::Kind::Move, dir * 0.001f});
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

}  // namespace ss
