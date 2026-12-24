#include <doctest/doctest.h>

#include "TestWorld.hpp"
#include "core/Tuning.hpp"

using namespace ss;
using namespace ss::test;

TEST_CASE("the hero spawns, falls and stands at the campfire") {
    World w;
    w.settle();
    CHECK(w.hero().body.grounded);
    CHECK(w.hero().state() == PlayerStateId::Idle);
    CHECK(w.hero().position().y == doctest::Approx(304.0f));
}

TEST_CASE("jump buffer: a press shortly before landing still jumps") {
    World w;
    w.settle();
    w.step(press(true));
    InputFrame hold;
    hold.jumpHeld = true;
    // Rise and fall; press again a few ticks before touching down.
    int guard = 0;
    while (w.hero().body.velocity.y <= 0.0f && guard++ < 200) w.step(hold);
    guard = 0;
    while (w.hero().position().y < 304.0f - 6.0f && guard++ < 200) w.step();
    REQUIRE_FALSE(w.hero().body.grounded);
    w.step(press(true));  // pressed in the air, within the 16-tick buffer
    bool jumpedAgain = false;
    for (int i = 0; i < tuning::move::kJumpBufferTicks; ++i) {
        w.step(hold);
        if (w.hero().body.velocity.y < -200.0f) jumpedAgain = true;
    }
    CHECK(jumpedAgain);
}

TEST_CASE("jump buffer expires: a press long before landing does nothing") {
    World w;
    w.settle();
    w.step(press(true));
    InputFrame hold;
    hold.jumpHeld = true;
    int guard = 0;
    while (w.hero().body.velocity.y <= 0.0f && guard++ < 200) w.step(hold);
    w.step(press(true));  // at the apex: far more than 16 ticks from the ground
    guard = 0;
    while (!w.hero().body.grounded && guard++ < 200) w.step();
    w.step({}, 4);
    CHECK(w.hero().body.velocity.y == doctest::Approx(0.0f));
    CHECK(w.hero().body.grounded);
}

namespace {

// Walk right off the raised step (columns 30..37, top at y 272) and report
// how many ticks after leaving the edge the hero has been airborne.
int walkOffLedge(World& w, InputFrame& run) {
    // Get onto the step: walk right and hop up.
    int guard = 0;
    while (w.hero().position().x < 470.0f && guard++ < 600) {
        InputFrame f = run;
        // A held jump clears the two-tile step; a tap would be cut short.
        f.jumpHeld = w.hero().position().x > 430.0f;
        f.jumpPressed = f.jumpHeld && w.hero().body.grounded;
        w.step(f);
    }
    guard = 0;
    while (!(w.hero().body.grounded && w.hero().position().y < 280.0f) && guard++ < 300) w.step(run);
    guard = 0;
    while (w.hero().body.grounded && guard++ < 600) w.step(run);
    return guard;
}

}  // namespace

TEST_CASE("coyote time: a jump just after leaving a ledge still works") {
    World w;
    w.settle();
    // Clear the goblin out of the way so the test only measures movement.
    for (auto& e : w.sim->room().entities()) e->teleport({1300.0f, 256.0f});
    InputFrame run;
    run.moveX = 1.0f;
    walkOffLedge(w, run);
    REQUIRE_FALSE(w.hero().body.grounded);
    w.step(run, tuning::move::kCoyoteTicks - 4);
    w.step(press(true, false, 1.0f));
    CHECK(w.hero().body.velocity.y < -200.0f);
}

TEST_CASE("coyote time runs out") {
    World w;
    w.settle();
    for (auto& e : w.sim->room().entities()) e->teleport({1300.0f, 256.0f});
    InputFrame run;
    run.moveX = 1.0f;
    walkOffLedge(w, run);
    w.step(run, tuning::move::kCoyoteTicks + 2);
    w.step(press(true, false, 1.0f));
    CHECK(w.hero().body.velocity.y > 0.0f);
}

TEST_CASE("running reaches full speed in about six ticks") {
    World w;
    w.settle();
    InputFrame run;
    run.moveX = 1.0f;
    w.step(run, 7);
    CHECK(w.hero().body.velocity.x == doctest::Approx(tuning::move::kRunSpeed));
    w.step({}, 5);
    CHECK(w.hero().body.velocity.x == doctest::Approx(0.0f));
}
