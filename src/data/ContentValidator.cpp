#include "data/ContentValidator.hpp"

#include <algorithm>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>

#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "world/Tilemap.hpp"
#include "world/Traversal.hpp"

namespace ss {
namespace {

bool hasCampfire(const RoomData& room) {
    return std::any_of(room.spawns.begin(), room.spawns.end(), [](const SpawnRow& s) { return s.kind == SpawnKind::Campfire; });
}

std::string join(const std::set<std::string>& items) {
    if (items.empty()) return "none";
    std::string out;
    for (const std::string& s : items) out += (out.empty() ? "" : ", ") + s;
    return out;
}

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\t')) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

// The text between the first pair of backticks, or empty.
std::string backticked(const std::string& line) {
    std::size_t a = line.find('`');
    if (a == std::string::npos) return {};
    std::size_t b = line.find('`', a + 1);
    if (b == std::string::npos) return {};
    return line.substr(a + 1, b - a - 1);
}

bool licenceAllowed(const std::string& license) {
    // NC and ND variants are refused even though they contain "CC BY".
    if (license.find("NC") != std::string::npos || license.find("ND") != std::string::npos) return false;
    return license.find("CC0") != std::string::npos || license.find("CC BY") != std::string::npos ||
           license.find("OFL") != std::string::npos;
}

}  // namespace

std::set<std::string> reachableRooms(const ContentDb& db, const std::string& start, const std::set<std::string>& abilities,
                                     int bossesDefeated) {
    std::set<std::string> seen;
    if (db.room(start) == nullptr) return seen;
    std::deque<std::string> open{start};
    seen.insert(start);
    while (!open.empty()) {
        std::string id = open.front();
        open.pop_front();
        const RoomData* room = db.room(id);
        if (room == nullptr) continue;
        for (const RoomLinkRow& l : room->links) {
            if (l.sealed) continue;
            if (!l.requiredAbilityId.empty() && !abilities.contains(l.requiredAbilityId)) continue;
            if (l.requiredBosses > bossesDefeated) continue;
            if (db.room(l.targetRoomId) == nullptr) continue;
            if (seen.insert(l.targetRoomId).second) open.push_back(l.targetRoomId);
        }
    }
    return seen;
}

std::vector<ReachStage> stagedReach(const ContentDb& db, const std::string& start) {
    std::vector<ReachStage> stages;
    std::set<std::string> abilities;
    for (const auto& [id, ability] : db.abilities())
        if (ability.starting) abilities.insert(id);
    std::set<std::string> beaten;
    for (int guard = 0; guard < 16; ++guard) {
        ReachStage stage{abilities, static_cast<int>(beaten.size()), reachableRooms(db, start, abilities, static_cast<int>(beaten.size()))};
        stages.push_back(stage);
        bool progressed = false;
        for (const auto& [id, boss] : db.bosses()) {
            if (beaten.contains(id) || !stage.rooms.contains(boss.arenaRoomId)) continue;
            beaten.insert(id);
            if (!boss.rewardAbilityId.empty()) abilities.insert(boss.rewardAbilityId);
            progressed = true;
        }
        if (!progressed) break;
    }
    return stages;
}

void checkWorldGraph(const ContentDb& db, ValidationReport& report, const std::string& start) {
    if (db.room(start) == nullptr) {
        report.errors.push_back("rooms: start room '" + start + "' does not exist");
        return;
    }
    // FK checks the row parser cannot make: abilities named by links and bosses.
    for (const auto& [id, room] : db.rooms())
        for (const RoomLinkRow& l : room.links)
            if (!l.requiredAbilityId.empty() && db.ability(l.requiredAbilityId) == nullptr)
                report.errors.push_back("room_links row '" + l.id + "': required_ability_id '" + l.requiredAbilityId +
                                        "' does not exist in abilities");
    for (const auto& [id, boss] : db.bosses())
        if (!boss.rewardAbilityId.empty() && db.ability(boss.rewardAbilityId) == nullptr)
            report.errors.push_back("bosses row '" + id + "': reward_ability_id '" + boss.rewardAbilityId + "' does not exist");

    // R3 + R4: staged search in ability order.
    std::vector<ReachStage> stages = stagedReach(db, start);
    for (std::size_t i = 0; i < stages.size(); ++i) {
        const ReachStage& s = stages[i];
        report.notes.push_back("stage " + std::to_string(i + 1) + ": abilities {" + join(s.abilities) + "}, bosses down " +
                               std::to_string(s.bossesDefeated) + ", rooms reachable " + std::to_string(s.rooms.size()));
        // No softlock: from every room reachable at this stage there is a way
        // back to some campfire with the same abilities.
        for (const std::string& r : s.rooms) {
            std::set<std::string> back = reachableRooms(db, r, s.abilities, s.bossesDefeated);
            bool rest = std::any_of(back.begin(), back.end(), [&](const std::string& b) { return hasCampfire(*db.room(b)); });
            if (!rest)
                report.errors.push_back("rooms row '" + r + "': no way back to a campfire with abilities {" + join(s.abilities) +
                                        "} (rule R4, softlock)");
        }
    }
    const std::set<std::string>& all = stages.back().rooms;
    for (const auto& [id, room] : db.rooms())
        if (!all.contains(id))
            report.errors.push_back("rooms row '" + id + "': not reachable from " + start +
                                    " even with every ability the slice grants (rule R3)");

    // R6, first half: every area that has rooms has a campfire.
    std::map<std::string, bool> areaFire;
    for (const auto& [id, room] : db.rooms()) areaFire[room.row.areaId] = areaFire[room.row.areaId] || hasCampfire(room);
    for (const auto& [area, fire] : areaFire)
        if (!fire) report.errors.push_back("areas row '" + area + "': has no campfire (rule R6)");

    // R13: rooms do not overlap on the map.
    for (auto a = db.rooms().begin(); a != db.rooms().end(); ++a) {
        for (auto b = std::next(a); b != db.rooms().end(); ++b) {
            const RoomRow& p = a->second.row;
            const RoomRow& q = b->second.row;
            bool overlap = p.mapX < q.mapX + q.widthTiles && q.mapX < p.mapX + p.widthTiles && p.mapY < q.mapY + q.heightTiles &&
                           q.mapY < p.mapY + p.heightTiles;
            if (overlap) report.errors.push_back("rooms rows '" + p.id + "' and '" + q.id + "': overlap on the map (rule R13)");
        }
    }
    std::size_t sealed = 0;
    for (const auto& [id, room] : db.rooms())
        sealed += static_cast<std::size_t>(std::count_if(room.links.begin(), room.links.end(), [](const RoomLinkRow& l) { return l.sealed; }));
    report.notes.push_back("rooms " + std::to_string(db.rooms().size()) + ", sealed exits to planned rooms " + std::to_string(sealed));
}

namespace {

Tilemap roomTiles(const RoomData& room) {
    // Built the way RoomFactory builds it: open sides where links are.
    Tilemap tiles = Tilemap::fromRows(room.tiles);
    for (const RoomLinkRow& link : room.links)
        if (link.edge == LinkEdge::Left || link.edge == LinkEdge::Right)
            tiles.setEdgeOpen(link.edge == LinkEdge::Right, link.spanFrom, link.spanTo, true);
    return tiles;
}

bool sideLink(const RoomLinkRow& l) { return l.edge == LinkEdge::Left || l.edge == LinkEdge::Right; }

}  // namespace

Vec2 linkEntryFeet(const RoomData& room, const RoomLinkRow& l) {
    // Same spot WorldSim::enterRoomByLink puts the hero on.
    int tx = l.edge == LinkEdge::Left ? 0 : room.row.widthTiles - 1;
    int ty = l.spanTo;
    while (ty < room.row.heightTiles && !solidTile(room.tiles[static_cast<std::size_t>(ty)][static_cast<std::size_t>(tx)])) ++ty;
    float x = l.edge == LinkEdge::Left ? 14.0f : static_cast<float>(room.row.widthTiles * Tilemap::kTile) - 14.0f;
    return {x, static_cast<float>(ty * Tilemap::kTile)};
}

static bool linkExitReachable(const TraversalMap& map, const std::vector<bool>& seen, const RoomLinkRow& l) {
    bool right = l.edge == LinkEdge::Right;
    for (std::size_t i = 0; i < map.nodes().size(); ++i) {
        if (!seen[i]) continue;
        int row = map.nodes()[i].row - 1;  // WorldSim::checkLinks reads the row above the feet
        if (row < l.spanFrom || row >= l.spanTo) continue;
        if (map.leaves(static_cast<int>(i), right)) return true;
    }
    return false;
}

void checkRoomTraversal(const ContentDb& db, ValidationReport& report) {
    std::size_t ways = 0, spots = 0;
    for (const auto& [id, room] : db.rooms()) {
        const std::string where = "rooms row '" + id + "'";
        if (room.row.widthTiles * Tilemap::kTile < tuning::kViewW || room.row.heightTiles * Tilemap::kTile < tuning::kViewH)
            report.errors.push_back(where + ": smaller than one screen, the camera would show the void (rule R16)");
        // R17: a side door meets its partner at the same height on the map.
        for (const RoomLinkRow& l : room.links) {
            if (!sideLink(l) || l.sealed) continue;
            const RoomData* other = db.room(l.targetRoomId);
            if (other == nullptr) continue;
            for (const RoomLinkRow& b : other->links) {
                if (b.id != l.targetLinkId) continue;
                int a0 = room.row.mapY + l.spanTo, b0 = other->row.mapY + b.spanTo;
                if (a0 != b0)
                    report.errors.push_back("room_links row '" + l.id + "': its floor is on map row " + std::to_string(a0) +
                                            ", the partner '" + b.id + "' on row " + std::to_string(b0) + " (rule R17)");
            }
        }
        Tilemap tiles = roomTiles(room);
        TraversalMap walk(tiles, JumpModel::comfortable(), false);
        TraversalMap dash(tiles, JumpModel::comfortable(), true);
        std::vector<int> entries;
        for (const RoomLinkRow& l : room.links) {
            if (!sideLink(l) || l.sealed) continue;
            int entry = walk.nodeAt(linkEntryFeet(room, l));
            if (entry < 0) {
                report.errors.push_back("room_links row '" + l.id + "': the hero would enter where there is no floor to stand on (rule R14)");
                continue;
            }
            entries.push_back(entry);
            std::vector<bool> seen = walk.reachable(entry);
            for (const RoomLinkRow& b : room.links) {
                if (&b == &l || !sideLink(b) || b.sealed) continue;
                ++ways;
                if (!linkExitReachable(walk, seen, b))
                    report.errors.push_back(where + ": no comfortable way from '" + l.id + "' to '" + b.id +
                                            "' without abilities (rule R14)");
            }
        }
        if (entries.empty()) continue;
        // R15: every spot the hero can reach leads back out of the room.
        std::vector<bool> seen = walk.reachable(entries);
        int traps = 0;
        std::string firstTrap;
        for (std::size_t i = 0; i < walk.nodes().size(); ++i) {
            if (!seen[i]) continue;
            ++spots;
            std::vector<bool> from = walk.reachable(static_cast<int>(i));
            bool out = false;
            for (const RoomLinkRow& b : room.links)
                if (sideLink(b) && !b.sealed && linkExitReachable(walk, from, b)) out = true;
            if (out) continue;
            if (traps++ == 0) {
                const TraversalMap::Node& n = walk.nodes()[i];
                firstTrap = "(" + std::to_string(n.col) + ", " + std::to_string(n.row) + ")";
            }
        }
        if (traps > 0)
            report.errors.push_back(where + ": " + std::to_string(traps) + " reachable spot(s) with no comfortable way out, first at tile " +
                                    firstTrap + " (rule R15, softlock)");
        // Pickups, fires and the stall.
        std::vector<int> dashEntries;
        for (int e : entries) dashEntries.push_back(dash.nodeAt(walk.nodes()[static_cast<std::size_t>(e)].feet()));
        std::vector<bool> dashSeen = dash.reachable(dashEntries);
        for (const SpawnRow& s : room.spawns) {
            if (s.kind != SpawnKind::Pickup && s.kind != SpawnKind::Campfire && s.kind != SpawnKind::Shop) continue;
            int n = walk.nodeAt(Vec2{s.x, s.y});
            if (n >= 0 && seen[static_cast<std::size_t>(n)]) continue;
            int d = dash.nodeAt(Vec2{s.x, s.y});
            if (d >= 0 && dashSeen[static_cast<std::size_t>(d)] && s.kind == SpawnKind::Pickup) {
                report.notes.push_back("entity_spawns row '" + s.id + "': reached with Lesat (a reason to come back)");
                continue;
            }
            report.errors.push_back("entity_spawns row '" + s.id + "': not on a spot the hero can reach (rule R14)");
        }
    }
    report.notes.push_back("room ways checked with the jump arc " + std::to_string(ways) + ", reachable standing spots " +
                           std::to_string(spots));
}

std::vector<CreditEntry> parseCredits(const std::string& markdown) {
    std::vector<CreditEntry> out;
    std::istringstream in(markdown);
    std::string line;
    CreditEntry* cur = nullptr;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.rfind("### ", 0) == 0) {
            out.push_back({});
            cur = &out.back();
            cur->title = line.substr(4);
            continue;
        }
        if (line.rfind("## ", 0) == 0) {
            cur = nullptr;
            continue;
        }
        if (cur == nullptr) continue;
        if (line.rfind("- Folder:", 0) == 0 || line.rfind("- File:", 0) == 0) {
            std::string p = backticked(line);
            if (!p.empty()) cur->paths.push_back(p);
        } else if (line.rfind("- License:", 0) == 0) {
            cur->license = trim(line.substr(10));
        }
        if (line.find("help from AI") != std::string::npos || line.find("AI-assisted") != std::string::npos)
            cur->aiAssisted = true;
    }
    return out;
}

void checkAssetCredits(const std::vector<std::string>& assetPaths, const std::vector<CreditEntry>& credits,
                       ValidationReport& report) {
    std::size_t checked = 0;
    for (const std::string& path : assetPaths) {
        if (path.rfind("assets/", 0) != 0) continue;
        ++checked;
        const CreditEntry* match = nullptr;
        std::size_t best = 0;
        for (const CreditEntry& c : credits) {
            for (const std::string& p : c.paths) {
                bool folder = !p.empty() && p.back() == '/';
                bool hit = folder ? path.rfind(p, 0) == 0 : path == p;
                if (hit && p.size() > best) {
                    best = p.size();
                    match = &c;
                }
            }
        }
        if (match == nullptr) {
            report.errors.push_back("asset '" + path + "': no entry in assets/CREDITS.md (rule R12)");
        } else if (match->aiAssisted) {
            report.errors.push_back("asset '" + path + "': pack '" + match->title +
                                    "' is marked as made with AI help and may not ship (AGENTS.md section 5)");
        } else if (!licenceAllowed(match->license)) {
            report.errors.push_back("asset '" + path + "': licence '" + match->license + "' of '" + match->title +
                                    "' is not CC0, CC BY, CC BY-SA or OFL (rule R12)");
        }
    }
    report.notes.push_back("assets with a licence line: " + std::to_string(checked));
}

std::vector<std::string> usedAssetPaths(const ContentDb& db, const std::vector<std::string>& manifest) {
    std::set<std::string> paths;
    for (const std::string& m : manifest)
        if (m.rfind("assets/", 0) == 0) paths.insert(m);
    for (const auto& [id, b] : db.backdrops())
        for (const ParallaxLayerRow& l : b.layers)
            if (l.texture.rfind("procedural:", 0) != 0) paths.insert(l.texture);
    for (const auto& [id, a] : db.attacks())
        if (!a.projectileSprite.empty()) paths.insert(a.projectileSprite);
    for (const auto& [id, a] : db.areas())
        if (!a.musicTrack.empty()) paths.insert(a.musicTrack);
    for (const auto& [id, b] : db.bosses())
        if (!b.musicTrack.empty()) paths.insert(b.musicTrack);
    return {paths.begin(), paths.end()};
}

std::vector<std::string> readManifest(const std::string& path) {
    std::vector<std::string> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line.rfind("stream ", 0) == 0) line = trim(line.substr(7));  // fetched after start, still shipped
        out.push_back(line);
    }
    return out;
}

}  // namespace ss
