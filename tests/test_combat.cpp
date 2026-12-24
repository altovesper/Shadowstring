#include <doctest/doctest.h>

#include "TestWorld.hpp"
#include "components/HitRegistry.hpp"
#include "entities/Enemy.hpp"

using namespace ss;
using namespace ss::test;

TEST_CASE("hit registry records each target once per swing") {
    HitRegistry reg;
    CHECK(reg.record(EntityId{7}));
    CHECK_FALSE(reg.record(EntityId{7}));
    CHECK(reg.record(EntityId{8}));
    CHECK(reg.size() == 2);
    reg.clear();
    CHECK(reg.record(EntityId{7}));
}

TEST_CASE("hit registry stays safe when full") {
    HitRegistry reg;
    for (std::uint32_t i = 1; i <= HitRegistry::kCapacity + 4; ++i) reg.record(EntityId{i});
    CHECK(reg.size() == HitRegistry::kCapacity);
}

namespace {

Enemy* firstGoblin(World& w) {
    for (auto& e : w.sim->room().entities())
        if (e->kind() == Entity::Kind::Enemy && static_cast<Enemy&>(*e).archetype().id == "enemy.goblin")
            return static_cast<Enemy*>(e.get());
    return nullptr;
}

}  // namespace

TEST_CASE("one slash lands once, freezes the world and grants Bara") {
    World w;
    w.settle();
    Enemy* goblin = firstGoblin(w);
    REQUIRE(goblin != nullptr);
    goblin->teleport(w.hero().position() + Vec2{26.0f, 0.0f});
    int hpBefore = goblin->health.current;
    w.step(press(false, true));
    int hits = 0, stopped = 0;
    for (int i = 0; i < 30; ++i) {
        int hp = goblin->health.current;
        w.step();
        if (goblin->health.current < hp) ++hits;
        if (w.sim->hitStop().active()) ++stopped;
    }
    CHECK(hits == 1);
    CHECK(goblin->health.current == hpBefore - 1);
    CHECK(stopped >= 5);
    CHECK(w.hero().ember() == 1);
}

TEST_CASE("i-frames: the hero cannot be hurt twice in a row") {
    World w;
    w.settle();
    Enemy* goblin = firstGoblin(w);
    REQUIRE(goblin != nullptr);
    // Park the goblin on the hero: contact damage applies once, then i-frames.
    int hp = w.hero().health.current;
    for (int i = 0; i < 60; ++i) {
        goblin->teleport(w.hero().position());
        w.step();
    }
    CHECK(w.hero().health.current == hp - 1);
    CHECK(w.hero().hurtbox.invulnerableTicks > 0);
}

TEST_CASE("three slashes kill a goblin and pay out Keping") {
    World w;
    w.settle();
    Enemy* goblin = firstGoblin(w);
    REQUIRE(goblin != nullptr);
    EntityId id = goblin->id();
    for (int swing = 0; swing < 3; ++swing) {
        if (Entity* e = w.sim->room().find(id)) e->teleport(w.hero().position() + Vec2{26.0f, 0.0f});
        w.step(press(false, true));
        w.step({}, 29);  // one swing is 28 ticks; the hit keeps the goblin stunned
    }
    w.step({}, 120);
    CHECK(w.sim->room().find(id) == nullptr);
    CHECK(w.hero().shards() == 6);
}
