#pragma once

#include <set>
#include <string>
#include <vector>

namespace ss {

class ContentDb;

// Checks that need the whole world or files outside the content tables:
// reachability in ability order (docs/ERD.md R3, R4), a campfire per area
// and a way back to one from every room (R6), map overlap (R13) and asset
// licences (R12). Row-level rules stay in ContentDb::validate.
struct ValidationReport {
    std::vector<std::string> errors;
    std::vector<std::string> notes;  // what was checked, for the build log
    bool ok() const { return errors.empty(); }
};

// One step of the staged search: what the hero holds and what that opens.
struct ReachStage {
    std::set<std::string> abilities;
    int bossesDefeated = 0;
    std::set<std::string> rooms;
};

// Breadth-first search over room links from `start`, given what the hero
// holds. Sealed links never open; a link opens when its ability is held and
// enough bosses are down.
std::set<std::string> reachableRooms(const ContentDb& db, const std::string& start, const std::set<std::string>& abilities,
                                     int bossesDefeated);

// The staged search: reach what you can, beat every boss whose arena you
// reached, take its reward, repeat. Returns one stage per round.
std::vector<ReachStage> stagedReach(const ContentDb& db, const std::string& start);

void checkWorldGraph(const ContentDb& db, ValidationReport& report, const std::string& start = "room.camp_01");

struct CreditEntry {
    std::string title;
    std::vector<std::string> paths;  // folders (prefix match) and single files
    std::string license;
    bool aiAssisted = false;
};

std::vector<CreditEntry> parseCredits(const std::string& markdown);

// Every `assets/...` path the game ships or names must sit under a credits
// entry whose licence is CC0, CC BY, CC BY-SA or OFL, and not under a pack
// marked as made with AI help.
void checkAssetCredits(const std::vector<std::string>& assetPaths, const std::vector<CreditEntry>& credits,
                       ValidationReport& report);

// Asset paths named by content rows (backdrop layers, projectile sprites)
// plus every `assets/` line of the staging manifest.
std::vector<std::string> usedAssetPaths(const ContentDb& db, const std::vector<std::string>& manifest);

// Reads content/gamedata.txt: one staged path per line, '#' comments.
std::vector<std::string> readManifest(const std::string& path);

}  // namespace ss
