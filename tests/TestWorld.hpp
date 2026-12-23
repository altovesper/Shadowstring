#pragma once

// A headless world for tests: real content, real simulation, no window.

#include <memory>
#include <string>

#include "core/Input.hpp"
#include "core/Settings.hpp"
#include "data/ContentDb.hpp"
#include "entities/Player.hpp"
#include "world/WorldSim.hpp"

namespace ss::test {

inline const ContentDb& content() {
    static const ContentDb db = ContentDb::loadFromDirectory(SHADOW_CONTENT_DIR);
    return db;
}

struct World {
    Settings settings;
    std::unique_ptr<WorldSim> sim;

    // By default the last forest room before the arena, walked into from
    // its left door: a long flat floor (y 304) with goblins and mushrooms.
    explicit World(const std::string& room = "room.wood_05", const std::string& via = "") {
        std::string link = via.empty() && room == "room.wood_05" ? std::string("link.wood_05.left") : via;
        sim = std::make_unique<WorldSim>(WorldSim::Services{content(), settings}, room, nullptr, link);
    }
    World(const std::string& room, const SaveData& save) {
        sim = std::make_unique<WorldSim>(WorldSim::Services{content(), settings}, room, &save);
    }

    Player& hero() { return sim->player(); }

    void step(const InputFrame& in = {}, int ticks = 1) {
        for (int i = 0; i < ticks; ++i) sim->tick(in);
    }
    // Runs idle ticks until the hero stands on the ground (or gives up).
    void settle(int maxTicks = 240) {
        for (int i = 0; i < maxTicks && !hero().body.grounded; ++i) step();
        step({}, 10);
    }
};

inline InputFrame press(bool jump = false, bool attack = false, float moveX = 0.0f, bool dash = false) {
    InputFrame f;
    f.moveX = moveX;
    f.jumpPressed = jump;
    f.jumpHeld = jump;
    f.attackPressed = attack;
    f.dashPressed = dash;
    return f;
}

}  // namespace ss::test
