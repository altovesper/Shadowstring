#pragma once

#include <string>
#include <vector>

#include "combat/FrameData.hpp"
#include "data/Rows.hpp"

namespace ss {

// What a boss attack does beyond its frame data; chosen from the attack id.
// Hoist (added 25 Dec 2026): the threads haul the puppet up over the hero
// and drop it, and the landing sends a shock along the floor.
enum class BossMove : std::uint8_t { Sweep, Blink, Volley, Thorns, Hoist };

// One selectable attack inside a phase: the boss_attacks row, the shared
// frame data and the wind-up after the phase speed has been applied.
struct BossAttackDef {
    const BossAttackRow* use = nullptr;
    const FrameData* frames = nullptr;
    BossMove move = BossMove::Sweep;
    int startup = 1;   // telegraph ticks in this phase (boss_rules::scaledStartup)
    int recover = 0;   // recovery + punish_ticks: the window to strike back

    int activeEnd() const { return startup + frames->active; }
    int total() const { return activeEnd() + recover; }
};

// One phase = one shadow string (docs/ERD.md boss_phases).
struct BossPhase {
    const PhaseRow* row = nullptr;
    std::vector<BossAttackDef> attacks;
};

BossMove bossMoveFor(const std::string& attackId);

}  // namespace ss
