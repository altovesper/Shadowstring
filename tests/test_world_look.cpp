#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "TestWorld.hpp"
#include "core/Tuning.hpp"
#include "world/Tilemap.hpp"

using namespace ss;
using namespace ss::test;

TEST_CASE("a thin block floating free of the walls is a ledge, ground is not") {
    std::vector<std::string> rows = {
        "#..........#",
        "#..####....#",
        "#..........#",
        "#......##..#",
        "#......##..#",
        "#......##..#",
        "############",
    };
    Tilemap map = Tilemap::fromRows(rows);
    map.buildVisuals(1);
    REQUIRE(map.ledges().size() == 1);
    CHECK(map.ledges()[0].x0 == 3);
    CHECK(map.ledges()[0].x1 == 6);
    CHECK(map.ledges()[0].y == 1);
    CHECK(map.ledgeCell(4, 1));
    // The pillar stands on the floor: earth, not a shelf.
    CHECK_FALSE(map.ledgeCell(7, 4));
    CHECK_FALSE(map.ledgeCell(5, 6));
}

TEST_CASE("blocks three tiles thick or touching a wall stay earth") {
    std::vector<std::string> rows = {
        "#..........#",
        "####.......#",
        "#.....###..#",
        "#.....###..#",
        "#.....###..#",
        "#..........#",
        "############",
    };
    Tilemap map = Tilemap::fromRows(rows);
    map.buildVisuals(1);
    CHECK(map.ledges().empty());
}

TEST_CASE("the shipped forest has stone ledges where blocks float") {
    World w("room.wood_02", "link.wood_02.left");
    CHECK_FALSE(w.sim->room().tiles().ledges().empty());
}

TEST_CASE("wood_03 frames the thorn pit before the first jump") {
    // Walk in from wood_02 and stand on the high ledge above the pit.
    World w("room.wood_03", "link.wood_03.left");
    w.settle();
    InputFrame right;
    right.moveX = 1.0f;
    for (int i = 0; i < 40; ++i) w.step(right);
    w.step({}, 120);
    REQUIRE(w.hero().body.grounded);
    REQUIRE(w.hero().position().y < 200.0f);  // still up on the ledge
    float viewBottom = w.sim->camera().view(1.0f).y + static_cast<float>(tuning::kViewH);
    // Thorn cells are row 18 (y 288..304); their spikes must be in view.
    CHECK(viewBottom >= 300.0f);
    CHECK(w.sim->camera().hint().y > 30.0f);
}
