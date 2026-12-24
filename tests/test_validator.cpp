#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>

#include <nlohmann/json.hpp>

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

namespace {

// The shipped content with one room file rewritten, loaded from a copy.
ContentDb contentWithRoom(const std::string& file, const std::function<void(nlohmann::json&)>& edit) {
    namespace fs = std::filesystem;
    fs::path root = fs::temp_directory_path() / "shadow_validator_case";
    fs::remove_all(root);
    fs::copy(SHADOW_CONTENT_DIR, root, fs::copy_options::recursive);
    fs::path roomFile = root / "rooms" / file;
    nlohmann::json doc;
    {
        std::ifstream in(roomFile);
        in >> doc;
    }
    edit(doc);
    {
        std::ofstream out(roomFile);
        out << doc.dump();
    }
    return ContentDb::loadFromDirectory(root.string() + "/");
}

ContentDb contentWithTiles(const std::string& file, const std::function<void(std::vector<std::string>&)>& edit) {
    return contentWithRoom(file, [&](nlohmann::json& doc) {
        std::vector<std::string> rows = doc["tiles"].get<std::vector<std::string>>();
        edit(rows);
        doc["tiles"] = rows;
    });
}

}  // namespace

TEST_CASE("the shipped rooms can be crossed with comfortable jumps and hold no trap") {
    ValidationReport report;
    checkRoomTraversal(test::content(), report);
    for (const std::string& e : report.errors) MESSAGE(e);
    CHECK(report.ok());
}

TEST_CASE("a wall too high to jump between two doors is caught (R14)") {
    ContentDb db = contentWithTiles("camp_01.json", [](std::vector<std::string>& rows) {
        for (int y = 11; y <= 15; ++y) rows[static_cast<std::size_t>(y)].replace(20, 2, "##");
    });
    ValidationReport report;
    checkRoomTraversal(db, report);
    CHECK(mentions(report, "no comfortable way from 'link.camp_01.left' to 'link.camp_01.right'"));
}

TEST_CASE("a pit too deep to climb out of is caught as a softlock (R15)") {
    ContentDb db = contentWithTiles("camp_01.json", [](std::vector<std::string>& rows) {
        for (int y = 16; y <= 18; ++y) rows[static_cast<std::size_t>(y)].replace(10, 4, "....");
    });
    ValidationReport report;
    checkRoomTraversal(db, report);
    CHECK(mentions(report, "rule R15, softlock"));
}

TEST_CASE("paired doors must put their floors on the same map row (R17)") {
    // camp_01 moved a tile down on the map: both of its doors now sit a
    // row below their partners.
    ContentDb db = contentWithRoom("camp_01.json", [](nlohmann::json& doc) { doc["room"]["map_y"] = 1; });
    ValidationReport report;
    checkRoomTraversal(db, report);
    CHECK(mentions(report, "'link.camp_01.left': its floor is on map row 17, the partner 'link.camp_02.right' on row 16 (rule R17)"));
}
