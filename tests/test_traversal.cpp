// Every room played through with keyboard input only.
//
// The routes below are recorded once by RouteBot (set SHADOW_RECORD_ROUTES
// to the tests/routes folder and run `shadow_tests -tc="route bot*"`) and
// kept as `--script` files. The replay tests feed those files through
// ScriptedInput into a headless world, tick by tick, exactly as the desktop
// build does with `--script`, and check the hero walks out of every door on
// the way. The same files run in the desktop build for a visual check:
//   shadowstring --room room.camp_01 --script tests/routes/forward.txt

#include <doctest/doctest.h>

#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "RouteBot.hpp"
#include "TestWorld.hpp"
#include "core/ScriptedInput.hpp"
#include "data/SaveData.hpp"

using namespace ss;
using namespace ss::test;

namespace {

const std::string kRoutes = std::string(SHADOW_CONTENT_DIR) + "../tests/routes/";

// A new game at the camp fire, nothing unlocked.
std::unique_ptr<World> newGame() { return std::make_unique<World>("room.camp_01"); }

// After the hexer: Lesat learned, resting at the fire before the arena.
std::unique_ptr<World> afterBoss() {
    World seed("room.camp_01");
    SaveData d = seed.sim->snapshot();
    d.lastCampfireId = "spawn.wood_05.campfire";
    d.set(FlagKind::Ability, "ability.dash");
    d.set(FlagKind::BossDefeated, "boss.hexer");
    return std::make_unique<World>("room.camp_01", d);
}

struct Route {
    const char* file;
    bool afterBoss;
    std::vector<RouteLeg> legs;
    std::vector<std::string> pickups;  // taken on the way
};

std::vector<Route> routes() {
    return {
        // Out of the camp to the gate, back, then the whole forest to the arena,
        // the wood_01 hollow on the way.
        {"forward.txt",
         false,
         {
             {"room.camp_01", {exitLeft()}},
             {"room.camp_02", {point(150.0f), exitRight()}},
             {"room.camp_01", {exitRight()}},
             {"room.wood_01", {pickup("spawn.wood_01.cache"), exitRight()}},
             {"room.wood_02", {exitRight()}},
             {"room.wood_03", {exitRight()}},
             {"room.wood_04", {exitRight()}},
             {"room.wood_05", {rest(), exitRight()}},
             {"room.wood_arena", {}},
         },
         {"spawn.wood_01.cache"}},
        // With Lesat: into the arena and all the way home, picking up the two
        // things only Lesat reaches.
        {"return.txt",
         true,
         {
             {"room.wood_05", {exitRight()}},
             {"room.wood_arena", {exitLeft()}},
             {"room.wood_05", {exitLeft()}},
             {"room.wood_04", {pickup("spawn.wood_04.cache"), exitLeft()}},
             {"room.wood_03", {exitLeft()}},
             {"room.wood_02", {pickup("spawn.wood_02.charm"), exitLeft()}},
             {"room.wood_01", {exitLeft()}},
             {"room.camp_01", {point(400.0f)}},
         },
         {"spawn.wood_04.cache", "spawn.wood_02.charm"}},
    };
}

std::vector<std::string> roomOrder(const Route& r) {
    std::vector<std::string> out;
    for (const RouteLeg& l : r.legs) out.push_back(l.room);
    return out;
}

}  // namespace

TEST_CASE("route bot records every route with keyboard input" * doctest::skip(std::getenv("SHADOW_RECORD_ROUTES") == nullptr)) {
    std::string dir = std::getenv("SHADOW_RECORD_ROUTES");
    for (const Route& r : routes()) {
        std::string file = r.file;
        CAPTURE(file);
        auto w = r.afterBoss ? afterBoss() : newGame();
        RouteBot bot(*w, r.afterBoss);
        bool ok = bot.play(r.legs, 60 * 120 * 10);
        for (const std::string& line : bot.log) MESSAGE(line);
        INFO(bot.failure);
        REQUIRE(ok);
        std::ofstream out(dir + "/" + r.file, std::ios::binary);
        out << toScript(bot.frames(), std::string("# ") + r.file +
                                          ": recorded by tests/RouteBot.hpp, replayed by tests/test_traversal.cpp\n");
    }
}

TEST_CASE("recorded routes walk out of every door with keyboard input only") {
    for (const Route& r : routes()) {
        std::string file = r.file;
        CAPTURE(file);
        std::ifstream probe(kRoutes + r.file);
        REQUIRE_MESSAGE(probe.good(), "missing route script ", kRoutes + r.file);
        ScriptedInput script = ScriptedInput::fromFile(kRoutes + r.file);
        auto w = r.afterBoss ? afterBoss() : newGame();
        std::vector<std::string> seen{w->sim->roomId()};
        int tick = 0;
        for (; !script.quitDue(tick) && tick < 60 * 120 * 10; ++tick) {
            w->sim->tick(script.sample(tick));
            if (w->sim->roomId() != seen.back()) seen.push_back(w->sim->roomId());
        }
        CHECK(w->sim->deaths() == 0);
        CHECK(seen == roomOrder(r));
        for (const std::string& id : r.pickups) {
            CAPTURE(id);
            CHECK(w->sim->progress().has(FlagKind::PickupTaken, id));
        }
        MESSAGE(std::string(r.file), ": ", seen.size(), " rooms in ", tick, " ticks");
    }
}
