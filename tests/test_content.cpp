#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "TestWorld.hpp"
#include "data/ContentDb.hpp"

using namespace ss;
using json = nlohmann::json;

namespace {

json smallRoom() {
    json doc;
    doc["room"] = {{"id", "room.test"}, {"area_id", "area.gloomwood"}, {"backdrop_id", "backdrop.gloomwood"},
                   {"width_tiles", 4}, {"height_tiles", 3}};
    doc["tiles"] = {"....", "....", "####"};
    doc["entity_spawns"] = json::array();
    return doc;
}

}  // namespace

TEST_CASE("the shipped content loads and passes validation") {
    const ContentDb& db = test::content();
    const RoomData* room = db.room("room.wood_05");
    REQUIRE(room != nullptr);
    CHECK(room->row.widthTiles == 96);
    CHECK(room->tiles.size() == 24u);
    CHECK(room->spawns.size() == 5u);  // four monsters and the campfire before the arena
    CHECK(db.rooms().size() == 8u);    // camp_01-02, wood_01-05, wood_arena (docs/FLOW.md)
    const BackdropRow* bd = db.backdrop("backdrop.gloomwood");
    REQUIRE(bd != nullptr);
    CHECK(bd->layers.size() >= 6u);
    CHECK(db.attack("attack.player.slash")->startupTicks == 6);
    CHECK(db.enemyType("enemy.goblin")->maxHp == 3);
}

TEST_CASE("room rows parse into the ERD shape") {
    json doc = smallRoom();
    doc["entity_spawns"].push_back({{"id", "s1"}, {"kind", "campfire"}, {"x", 24}, {"y", 32}, {"facing", "left"}});
    RoomData r = parseRoom(doc);
    CHECK(r.row.id == "room.test");
    REQUIRE(r.spawns.size() == 1u);
    CHECK(r.spawns[0].kind == SpawnKind::Campfire);
    CHECK(r.spawns[0].facing == Facing::Left);
    CHECK(r.spawns[0].roomId == "room.test");
}

TEST_CASE("bad rooms are rejected with the table and row named") {
    SUBCASE("tile row count") {
        json doc = smallRoom();
        doc["tiles"] = {"....", "####"};
        CHECK_THROWS_WITH_AS(parseRoom(doc), doctest::Contains("rooms row 'room.test'"), ContentError);
    }
    SUBCASE("unknown tile character") {
        json doc = smallRoom();
        doc["tiles"][0] = "..x.";
        CHECK_THROWS_AS(parseRoom(doc), ContentError);
    }
    SUBCASE("R5: enemy spawn without its type") {
        json doc = smallRoom();
        doc["entity_spawns"].push_back({{"id", "s1"}, {"kind", "enemy"}, {"x", 24}, {"y", 32}});
        CHECK_THROWS_WITH_AS(parseRoom(doc), doctest::Contains("entity_spawns row 's1'"), ContentError);
    }
    SUBCASE("spawn inside a wall") {
        json doc = smallRoom();
        doc["entity_spawns"].push_back({{"id", "s1"}, {"kind", "campfire"}, {"x", 24}, {"y", 40}});
        CHECK_THROWS_WITH_AS(parseRoom(doc), doctest::Contains("inside a solid or thorn tile"), ContentError);
    }
    SUBCASE("unknown enum value") {
        json doc = smallRoom();
        doc["entity_spawns"].push_back({{"id", "s1"}, {"kind", "treasure"}, {"x", 24}, {"y", 32}});
        CHECK_THROWS_WITH_AS(parseRoom(doc), doctest::Contains("expected one of"), ContentError);
    }
}

TEST_CASE("validation catches broken frame data and dangling keys") {
    ContentDb db;
    db.addAttacks(json::parse(R"({"attacks":[{"id":"a","startup_ticks":4,"active_ticks":4,"recovery_ticks":4,
        "damage":1,"attack_hitboxes":[{"from_tick":2,"to_tick":6,"box":[0,0,10,10]}]}]})"));
    CHECK_THROWS_WITH_AS(db.validate(), doctest::Contains("active window"), ContentError);

    ContentDb db2;
    db2.addEnemyTypes(json::parse(R"({"enemy_types":[{"id":"e","name_id":"E","name_en":"E","sprite_set":"x",
        "max_hp":2,"contact_damage":1,"attack_id":"missing","behavior":"patrol","move_speed":10,
        "aggro_range_px":10,"knockback_resist":0,"body":[0,0,1,1],"hurtbox":[0,0,1,1]}]})"));
    CHECK_THROWS_WITH_AS(db2.validate(), doctest::Contains("does not exist in attacks"), ContentError);
}

TEST_CASE("parseColor reads #RRGGBB and #RRGGBBAA") {
    CHECK(parseColor("#626981") == Color8{0x62, 0x69, 0x81, 0xFF});
    CHECK(parseColor("8C93A6A0") == Color8{0x8C, 0x93, 0xA6, 0xA0});
    CHECK_THROWS_AS(parseColor("#12"), ContentError);
}
