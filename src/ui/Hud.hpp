#pragma once

#include <vector>

#include "core/EventBus.hpp"

namespace ss {

class WorldSim;
struct Settings;

// HP diamonds, Bara bars and the Keping count, drawn at 480x270 with no
// panel behind them (docs/ART_DIRECTION.md 4.2). Listens to the event bus
// for the small reactions: a bar that lights up, a diamond that breaks.
class Hud {
public:
    explicit Hud(EventBus& bus);
    void tick(const WorldSim& world);
    void draw(const WorldSim& world, const Settings& settings) const;

private:
    std::vector<Subscription> subscriptions_;
    int emberFlash_ = 0;
    int emberFlashIndex_ = -1;
    int hpFlash_ = 0;
    int hpFlashIndex_ = -1;
    int lastHp_ = -1;
    int idleTicks_ = 0;
    float opacity_ = 1.0f;
    int shardsShown_ = 0;
};

}  // namespace ss
