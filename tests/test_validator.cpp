#include <doctest/doctest.h>

#include <algorithm>

#include "TestWorld.hpp"
#include "data/ContentValidator.hpp"

using namespace ss;

namespace {

bool mentions(const ValidationReport& r, const std::string& needle) {
    return std::any_of(r.errors.begin(), r.errors.end(), [&](const std::string& e) { return e.find(needle) != std::string::npos; });
}

}  // namespace

TEST_CASE("the shipped world graph is reachable in ability order, with no softlock") {
    ValidationReport report;
    checkWorldGraph(test::content(), report);
    for (const std::string& e : report.errors) MESSAGE(e);
    CHECK(report.ok());
    std::vector<ReachStage> stages = stagedReach(test::content(), "room.camp_01");
    REQUIRE(stages.size() >= 2u);
    // Every room is reachable before the first ability: the forest is the
    // tutorial, and its arena gives Lesat.
    CHECK(stages[0].rooms.size() == test::content().rooms().size());
    CHECK(stages.back().abilities.contains("ability.dash"));
}

TEST_CASE("a room behind an ability nobody grants is caught") {
    std::set<std::string> none;
    std::set<std::string> rooms = reachableRooms(test::content(), "room.camp_01", none, 0);
    CHECK(rooms.contains("room.wood_arena"));
    CHECK_FALSE(rooms.contains("room.mire_01"));  // sealed: planned, not built
}

TEST_CASE("CREDITS.md entries parse, and the AI-assisted pack is refused") {
    const std::string md = R"(## Art
### Hero Knight
- Folder: `assets/hero/hero-knight/`
- License: CC0 1.0

### Effects pack
- Folder: `assets/vfx/effects/`
- License: CC0 1.0
- Note: written with help from AI.

### Strict pack
- File: `assets/ui/strict.png`
- License: CC BY-NC 4.0
)";
    std::vector<CreditEntry> credits = parseCredits(md);
    REQUIRE(credits.size() == 3u);
    CHECK(credits[0].paths[0] == "assets/hero/hero-knight/");
    CHECK_FALSE(credits[0].aiAssisted);
    CHECK(credits[1].aiAssisted);

    ValidationReport r;
    checkAssetCredits({"assets/hero/hero-knight/Sprites/Idle.png", "assets/vfx/effects/a.png", "assets/ui/strict.png",
                       "assets/ui/unknown.png"},
                      credits, r);
    CHECK(mentions(r, "help"));
    CHECK(mentions(r, "CC BY-NC"));
    CHECK(mentions(r, "assets/ui/unknown.png"));
    CHECK_FALSE(mentions(r, "Idle.png"));
}
