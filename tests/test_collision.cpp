#include <doctest/doctest.h>

#include "components/PhysicsBody.hpp"
#include "world/Tilemap.hpp"

using namespace ss;

namespace {

Tilemap roomWithWall() {
    // 20 x 10 tiles: floor on row 9, a wall in column 10 rows 0..8.
    std::vector<std::string> rows(10, std::string(20, '.'));
    for (int y = 0; y < 9; ++y) rows[y][10] = '#';
    rows[9] = std::string(20, '#');
    return Tilemap::fromRows(rows);
}

}  // namespace

TEST_CASE("sweep stops flush against a wall") {
    Tilemap map = roomWithWall();
    Rect box{100.0f, 100.0f, 12.0f, 20.0f};
    SweepResult r = sweepAABB(map, box, {100.0f, 0.0f});
    CHECK(r.hitX);
    CHECK(r.box.right() == doctest::Approx(160.0f));
}

TEST_CASE("sweep never tunnels, even at absurd speed") {
    Tilemap map = roomWithWall();
    Rect box{20.0f, 100.0f, 12.0f, 20.0f};
    SweepResult r = sweepAABB(map, box, {5000.0f, 0.0f});
    CHECK(r.hitX);
    CHECK(r.box.right() <= 160.0f);
    SweepResult down = sweepAABB(map, box, {0.0f, 9000.0f});
    CHECK(down.landed);
    CHECK(down.box.bottom() == doctest::Approx(144.0f));
}

TEST_CASE("sweep resolves X then Y, so a diagonal slides along the floor") {
    Tilemap map = roomWithWall();
    Rect box{20.0f, 120.0f, 12.0f, 20.0f};  // bottom at 140, floor top at 144
    SweepResult r = sweepAABB(map, box, {30.0f, 30.0f});
    CHECK_FALSE(r.hitX);
    CHECK(r.landed);
    CHECK(r.box.x == doctest::Approx(50.0f));
    CHECK(r.box.bottom() == doctest::Approx(144.0f));
}

TEST_CASE("corner correction slides a rising box past a ledge corner") {
    // Ceiling tile at column 5, row 3 (x 80..96, y 48..64).
    std::vector<std::string> rows(10, std::string(20, '.'));
    rows[3][5] = '#';
    rows[9] = std::string(20, '#');
    Tilemap map = Tilemap::fromRows(rows);
    // The box overlaps the tile's left edge by 3 px while rising into it.
    Rect box{65.0f, 70.0f, 18.0f, 20.0f};
    SweepResult blocked = sweepAABB(map, box, {0.0f, -20.0f}, 0);
    CHECK(blocked.bumpedHead);
    SweepResult nudged = sweepAABB(map, box, {0.0f, -20.0f}, 4);
    CHECK_FALSE(nudged.bumpedHead);
    CHECK(nudged.corrected == doctest::Approx(-3.0f));
    CHECK(nudged.box.y == doctest::Approx(50.0f));
    // More than the allowance: stays blocked.
    Rect deep{70.0f, 70.0f, 18.0f, 20.0f};
    CHECK(sweepAABB(map, deep, {0.0f, -20.0f}, 4).bumpedHead);
}

TEST_CASE("outside the grid: walls left and right, floor below, open sky") {
    Tilemap map = Tilemap::fromRows(std::vector<std::string>(4, std::string(4, '.')));
    CHECK(map.solid(-1, 0));
    CHECK(map.solid(4, 0));
    CHECK(map.solid(0, 4));
    CHECK_FALSE(map.solid(0, -1));
}
