#pragma once

#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "data/Rows.hpp"

namespace ss {

class ContentError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Read-only content tables. This pass reads the JSON sources directly; the
// planned content.bin build step (docs/ERD.md) will produce the same rows.
class ContentDb {
public:
    static ContentDb loadFromDirectory(const std::string& contentRoot);

    void addAreas(const nlohmann::json& doc);
    void addBackdrops(const nlohmann::json& doc);
    void addAttacks(const nlohmann::json& doc);
    void addEnemyTypes(const nlohmann::json& doc);
    void addRoom(const nlohmann::json& doc);

    // Integrity rules from docs/ERD.md 4.1 that apply to the tables loaded
    // here (R1 keys, R5 spawns, R7 attacks, R10 parallax, R13 room size).
    void validate() const;

    const AreaRow* area(const std::string& id) const;
    const BackdropRow* backdrop(const std::string& id) const;
    const AttackRow* attack(const std::string& id) const;
    const EnemyTypeRow* enemyType(const std::string& id) const;
    const RoomData* room(const std::string& id) const;
    const std::map<std::string, AttackRow>& attacks() const { return attacks_; }
    const std::map<std::string, EnemyTypeRow>& enemyTypes() const { return enemyTypes_; }

private:
    std::map<std::string, AreaRow> areas_;
    std::map<std::string, BackdropRow> backdrops_;
    std::map<std::string, AttackRow> attacks_;
    std::map<std::string, EnemyTypeRow> enemyTypes_;
    std::map<std::string, RoomData> rooms_;
};

// Exposed for tests: parse one room document without touching the db.
RoomData parseRoom(const nlohmann::json& doc);
Color8 parseColor(const std::string& hex);

}  // namespace ss
