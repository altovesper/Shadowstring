#include <doctest/doctest.h>

#include <cmath>

#include "components/PhysicsBody.hpp"
#include "core/FixedClock.hpp"
#include "core/Tuning.hpp"
#include "world/Tilemap.hpp"

using namespace ss;

TEST_CASE("fixed clock runs 120 ticks per simulated second at any frame rate") {
    for (double fps : {30.0, 59.94, 60.0, 144.0, 240.0}) {
        FixedClock clock;
        int ticks = 0;
        int frames = static_cast<int>(std::round(fps * 10.0));
        for (int i = 0; i < frames; ++i) ticks += clock.advance(1.0 / fps);
        CAPTURE(fps);
        CHECK(ticks == doctest::Approx(1200).epsilon(0.002));
        CHECK(clock.alpha() >= 0.0f);
        CHECK(clock.alpha() <= 1.0f);
    }
}

TEST_CASE("fixed clock caps a long stall instead of spiralling") {
    FixedClock clock;
    CHECK(clock.advance(3.0) == FixedClock::kMaxSteps);
    // The backlog is dropped: the next normal frame runs a normal number of ticks.
    CHECK(clock.advance(1.0 / 60.0) <= 3);
}

TEST_CASE("a jump reaches the same apex at every frame rate") {
    // A flat floor with a tall open sky.
    std::vector<std::string> rows(30, std::string(20, '.'));
    rows[29] = std::string(20, '#');
    Tilemap map = Tilemap::fromRows(rows);

    auto apexFor = [&](double fps) {
        PhysicsBody body;
        body.collider = {-6.0f, -40.0f, 12.0f, 40.0f};
        Vec2 feet{160.0f, 29.0f * 16.0f};
        body.velocity.y = -tuning::move::kJumpVelocity;
        FixedClock clock;
        float top = feet.y;
        for (int frame = 0; frame < static_cast<int>(fps * 2.0); ++frame) {
            int steps = clock.advance(1.0 / fps);
            for (int i = 0; i < steps; ++i) {
                float g = body.velocity.y < 0.0f ? tuning::move::kGravityUp : tuning::move::kGravityDown;
                body.velocity.y = std::min(body.velocity.y + g * tuning::kDt, tuning::move::kMaxFall);
                body.integrate(feet, map, tuning::kDt);
                top = std::min(top, feet.y);
            }
        }
        CHECK(body.grounded);
        return 29.0f * 16.0f - top;
    };
    float at60 = apexFor(60.0);
    // v^2 / 2g = 330^2 / 2200 = 49.5 px, give or take one tick of travel.
    CHECK(at60 == doctest::Approx(49.5f).epsilon(0.06));
    CHECK(apexFor(30.0) == doctest::Approx(at60));
    CHECK(apexFor(144.0) == doctest::Approx(at60));
}
