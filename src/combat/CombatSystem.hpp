#pragma once

#include <memory>
#include <vector>

#include "entities/TickContext.hpp"

namespace ss {

class Entity;
class Player;

// Resolves every lit hitbox against the opposing team's hurtboxes once per
// tick. The hero's swings resolve first, so a monster killed this tick
// deals no damage back (docs/FONDASI.md 7.3).
class CombatSystem {
public:
    void resolve(Player& player, std::vector<std::unique_ptr<Entity>>& entities, TickContext& ctx);
    int hitsThisTick() const { return hits_; }

private:
    int hits_ = 0;
};

}  // namespace ss
