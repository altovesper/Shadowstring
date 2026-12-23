#pragma once

#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Rows.hpp"

namespace ss {

struct HitboxWindow {
    int fromTick = 0;  // inclusive, counted from the first startup tick
    int toTick = 0;    // exclusive
    Rect local{};      // relative to the feet, facing right
};

// Timing of one attack, shared by every actor that uses it (built from the
// `attacks` and `attack_hitboxes` rows by AttackLibrary).
struct FrameData {
    std::string id;
    int startup = 1;
    int active = 1;
    int recovery = 0;
    int cancelTick = -1;
    int damage = 1;
    float knockbackX = 0.0f;
    float knockbackY = 0.0f;
    int hitStop = 0;
    float trauma = 0.0f;
    Telegraph telegraph = Telegraph::None;
    std::vector<HitboxWindow> boxes;

    int total() const { return startup + active + recovery; }
    int activeEnd() const { return startup + active; }
    bool inStartup(int tick) const { return tick < startup; }
    bool inActive(int tick) const { return tick >= startup && tick < activeEnd(); }
    bool canCancel(int tick) const { return cancelTick >= 0 && tick >= cancelTick; }
};

}  // namespace ss
