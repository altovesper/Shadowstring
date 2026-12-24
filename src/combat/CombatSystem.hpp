#pragma once

#include <array>
#include <memory>
#include <vector>

#include "core/Math.hpp"

#include "entities/TickContext.hpp"

namespace ss {

class Entity;
class Player;
class Boss;

// Resolves every lit hitbox against the opposing team's hurtboxes once per
// tick. The hero's swings resolve first, so a monster killed this tick
// deals no damage back (docs/FONDASI.md 7.3).
class CombatSystem {
public:
    void resolve(Player& player, std::vector<std::unique_ptr<Entity>>& entities, TickContext& ctx);
    int hitsThisTick() const { return hits_; }

private:
    void strikeBoss(Player& player, Boss& boss, const std::array<Rect, 4>& boxes, std::size_t n, TickContext& ctx);
    bool bossStrikes(Player& player, Boss& boss, TickContext& ctx);
    int hits_ = 0;
};

}  // namespace ss
