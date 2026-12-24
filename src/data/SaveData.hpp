#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ss {

// docs/ERD.md 3.2: save_slots, save_flags and save_shades for one slot.
inline constexpr int kSaveFormatVersion = 2;
inline constexpr int kSlotCount = 3;
inline constexpr const char* kStartCampfire = "spawn.camp_01.campfire";

enum class FlagKind : std::uint8_t {
    Ability,
    BossDefeated,
    PickupTaken,
    RoomVisited,
    RoomMapped,
    LinkOpened,
    CharmOwned,
    CharmEquipped,
    StorySeen,
    Count
};

struct SaveFlag {
    FlagKind kind = FlagKind::RoomVisited;
    std::string contentId;
    int setAtMs = 0;
    bool operator==(const SaveFlag&) const = default;
};

// The Bayang left where the hero fell, holding the Keping they carried.
struct SaveShade {
    std::string roomId;
    float x = 0.0f;
    float y = 0.0f;
    int shards = 0;
    bool operator==(const SaveShade&) const = default;
};

struct SaveData {
    int formatVersion = kSaveFormatVersion;
    std::int64_t savedAt = 0;  // Unix seconds
    int playTimeMs = 0;
    std::string lastCampfireId = kStartCampfire;
    int hpMax = 5;
    int hp = 5;
    int emberMax = 9;
    int ember = 0;
    int shards = 0;
    int charmSlots = 3;
    int deaths = 0;
    int completionPct = 0;
    std::vector<SaveFlag> flags;
    std::optional<SaveShade> shade;

    bool has(FlagKind kind, const std::string& id) const {
        return std::any_of(flags.begin(), flags.end(), [&](const SaveFlag& f) { return f.kind == kind && f.contentId == id; });
    }
    // Sets a flag once; the first time it was set is kept.
    bool set(FlagKind kind, const std::string& id) {
        if (has(kind, id)) return false;
        flags.push_back({kind, id, playTimeMs});
        return true;
    }
    int count(FlagKind kind) const {
        return static_cast<int>(std::count_if(flags.begin(), flags.end(), [&](const SaveFlag& f) { return f.kind == kind; }));
    }
    bool operator==(const SaveData&) const = default;
};

}  // namespace ss
