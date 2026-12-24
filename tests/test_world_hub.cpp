#include <doctest/doctest.h>

#include "TestWorld.hpp"
#include "data/SaveCodec.hpp"
#include "entities/Campfire.hpp"
#include "entities/Enemy.hpp"
#include "entities/Pickup.hpp"

using namespace ss;
using namespace ss::test;

namespace {

InputFrame upTap() {
    InputFrame f;
    f.moveY = -1.0f;
    f.upPressed = true;
    return f;
}

Entity* first(World& w, Entity::Kind kind) {
    for (auto& e : w.sim->room().entities())
        if (e->kind() == kind) return e.get();
    return nullptr;
}

int count(World& w, Entity::Kind kind) {
    int n = 0;
    for (auto& e : w.sim->room().entities()) n += e->kind() == kind ? 1 : 0;
    return n;
}

}  // namespace

TEST_CASE("a new game starts at the camp fire, in the hub") {
    World w("room.camp_01");
    w.settle();
    CHECK(w.sim->roomId() == "room.camp_01");
    CHECK(w.hero().body.grounded);
    CHECK(w.sim->progress().has(FlagKind::RoomVisited, "room.camp_01"));
    CHECK(w.sim->progress().lastCampfireId == "spawn.camp_01.campfire");
    CHECK(count(w, Entity::Kind::Shop) == 1);
}

TEST_CASE("resting at a fire heals, fills Bara, brings monsters back and asks to save") {
    World w;  // wood_05, walked in from the left
    w.settle();
    // Kill one monster for good, hurt the hero, then rest at the fire.
    int before = count(w, Entity::Kind::Enemy);
    REQUIRE(before > 0);
    w.sim->room().entities().erase(std::find_if(w.sim->room().entities().begin(), w.sim->room().entities().end(),
                                                [](auto& e) { return e->kind() == Entity::Kind::Enemy; }));
    REQUIRE(count(w, Entity::Kind::Enemy) == before - 1);
    w.hero().health.current = 1;
    w.hero().setEmber(0);
    // Move every monster far away so none blocks the rest, then stand at the fire.
    auto* fire = static_cast<Campfire*>(first(w, Entity::Kind::Campfire));
    REQUIRE(fire != nullptr);
    for (auto& e : w.sim->room().entities())
        if (e->kind() == Entity::Kind::Enemy) e->teleport({300.0f, 304.0f});
    w.hero().teleport(fire->position() + Vec2{10.0f, 0.0f});
    w.settle();
    w.step(upTap());
    CHECK(w.sim->resting());
    CHECK(w.hero().resting());
    CHECK(w.hero().health.current == w.hero().health.max);
    CHECK(w.hero().ember() == w.hero().emberMax());
    w.step({}, 60);
    CHECK(count(w, Entity::Kind::Enemy) == before);  // the room was rebuilt
    CHECK(w.sim->takeSaveRequest());
    CHECK(w.sim->progress().lastCampfireId == "spawn.wood_05.campfire");
    // Any move gets up again, after the minimum kneel.
    w.step({}, 40);
    w.step(press(true));
    CHECK_FALSE(w.sim->resting());
}

TEST_CASE("a snapshot restores into a new world at its campfire with powers and flags") {
    World a;
    a.settle();
    a.hero().addShards(321);
    SaveData d = a.sim->snapshot();
    d.lastCampfireId = "spawn.wood_05.campfire";
    d.set(FlagKind::Ability, "ability.dash");
    d.set(FlagKind::BossDefeated, "boss.hexer");
    d.shade = SaveShade{"room.wood_04", 200.0f, 304.0f, 40};
    // Through the codec, as a real save would go.
    SaveData loaded = *SaveCodec::decode(SaveCodec::encode(d)).data;
    World b("room.camp_01", loaded);
    CHECK(b.sim->roomId() == "room.wood_05");
    CHECK(b.hero().shards() == 321);
    CHECK(b.hero().abilities().has(AbilityId::Dash));
    CHECK(b.sim->bossDefeated("boss.hexer"));
    REQUIRE(b.sim->shade());
    CHECK(b.sim->shade()->shards == 40);
    CHECK(std::abs(b.hero().position().x - 1318.0f) < 2.0f);
}

TEST_CASE("thorns cost one heart and put the hero back on safe ground") {
    World w("room.wood_03", "link.wood_03.left");
    w.settle();
    Vec2 safe = w.hero().position();
    int hp = w.hero().health.current;
    // Drop the hero straight into the gorge, between the first two piers.
    w.hero().teleport({15.0f * 16.0f + 8.0f, 260.0f});
    w.step({}, 30);
    CHECK(w.hero().health.current == hp - 1);
    w.step({}, 60);
    CHECK(std::abs(w.hero().position().x - safe.x) < 40.0f);
    CHECK(w.hero().position().y < 200.0f);
}

TEST_CASE("a pickup is taken once and stays taken in the save") {
    World w("room.wood_01", "link.wood_01.left");
    w.settle();
    auto* item = static_cast<Pickup*>(first(w, Entity::Kind::Pickup));
    REQUIRE(item != nullptr);
    std::string spawn = item->spawnId();
    int shards = w.hero().shards();
    w.hero().teleport(item->position());
    w.step({}, 4);
    CHECK(w.hero().shards() == shards + 25);
    CHECK(w.sim->progress().has(FlagKind::PickupTaken, spawn));
    CHECK(w.sim->takeSaveRequest());
    // A world restored from that save builds the room without it.
    SaveData d = w.sim->snapshot();
    d.lastCampfireId = "spawn.camp_01.campfire";
    World again("room.camp_01", d);
    World room("room.wood_01", "link.wood_01.left");
    CHECK(first(room, Entity::Kind::Pickup) != nullptr);  // a fresh world still has it
    CHECK(again.sim->progress().has(FlagKind::PickupTaken, spawn));
}

TEST_CASE("the false wall in wood_01 can be walked through") {
    World w("room.wood_01", "link.wood_01.left");
    const Tilemap& t = w.sim->room().tiles();
    // The face of the rock arch hides a hollow with the cache in it.
    CHECK(t.cell(56, 11) == Tilemap::Cell::False);
    CHECK_FALSE(t.solid(56, 11));
    CHECK(t.looksSolid(56, 11));
}

TEST_CASE("sealed ways never move the hero, and the prompt says what they need") {
    World w("room.camp_02", "link.camp_02.right");
    w.settle();
    // Walk left to the Tower Gate.
    InputFrame left;
    left.moveX = -1.0f;
    bool sawHint = false;
    for (int i = 0; i < 900; ++i) {
        left.jumpPressed = left.jumpHeld = (i % 60) < 12;  // over the broken stair
        w.step(left);
        if (w.sim->prompt() && w.sim->prompt()->text.find("Menara Dalang") != std::string::npos) sawHint = true;
    }
    CHECK(w.sim->roomId() == "room.camp_02");
    CHECK(sawHint);
}

TEST_CASE("buying the forest map marks every forest room as mapped") {
    World w("room.camp_01");
    w.settle();
    Entity* stall = first(w, Entity::Kind::Shop);
    REQUIRE(stall != nullptr);
    w.hero().teleport(stall->position());
    w.settle();
    w.step(upTap());
    CHECK_FALSE(w.sim->progress().has(FlagKind::RoomMapped, "room.wood_03"));  // no Keping yet
    w.hero().addShards(40);
    w.step({}, 2);
    w.step(upTap());
    CHECK(w.sim->progress().has(FlagKind::RoomMapped, "room.wood_03"));
    CHECK(w.hero().shards() == 10);
}

TEST_CASE("a flying eye hovers instead of falling") {
    World w("room.wood_02", "link.wood_02.left");
    Enemy* eye = nullptr;
    for (auto& e : w.sim->room().entities())
        if (e->kind() == Entity::Kind::Enemy && static_cast<Enemy&>(*e).flyer()) eye = static_cast<Enemy*>(e.get());
    REQUIRE(eye != nullptr);
    float y0 = eye->position().y;
    w.step({}, 240);
    CHECK(std::abs(eye->position().y - y0) < 40.0f);
}
