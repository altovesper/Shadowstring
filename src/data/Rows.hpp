#pragma once

// Plain row structs, one per content table in docs/ERD.md section 3.1.
// Rows are read once and never mutated while the game runs.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Math.hpp"

namespace ss {

struct Color8 {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;
    constexpr bool operator==(const Color8&) const = default;
};

// `shop` added 23 Dec 2026: the unattended stall in the hub.
enum class SpawnKind : std::uint8_t { Enemy, Boss, Pickup, Campfire, Hazard, Shop };
enum class RespawnRule : std::uint8_t { OnRest, Never, OnEnter };
enum class Behavior : std::uint8_t { Patrol, Chase, Flyer, Ambush, Turret };
enum class Telegraph : std::uint8_t { None, Flash, ShadowGrow, FloorGlow, Sound };
enum class BlendMode : std::uint8_t { Alpha, Additive };
enum class LinkEdge : std::uint8_t { Left, Right, Top, Bottom, Door };

struct AreaRow {
    std::string id;
    std::string nameId;
    std::string nameEn;
    int sortOrder = 0;
    bool isHub = false;
    std::string musicTrack;
    std::string paletteLut;
    std::array<Color8, 8> palette{};  // the 8x1 LUT, darkest first
    Color8 fogColor{};
    float fogOpacity = 0.0f;
    // Added 25 Dec 2026, read by world/Ambience: life per screen of room.
    int fireflies = 0;
    int leaves = 0;
    Color8 fireflyColor{0xFF, 0xD9, 0xA0, 0xFF};
};

struct ParallaxLayerRow {
    std::string id;
    std::string backdropId;
    int zOrder = 0;
    std::string texture;
    float depthX = 0.0f;
    float depthY = 0.0f;
    int offsetY = 0;
    bool repeatX = true;
    float driftX = 0.0f;
    Color8 tint{};
    BlendMode blend = BlendMode::Alpha;
    // Import helpers for layers cut from a larger painting (see ERD note).
    int srcY = 0;
    int scale = 1;
    bool blur = false;
};

struct BackdropRow {
    std::string id;
    std::string areaId;
    Color8 fogColor{};
    float fogDensity = 0.0f;
    float lightFlicker = 0.0f;
    std::vector<ParallaxLayerRow> layers;  // sorted by zOrder
};

struct RoomRow {
    std::string id;
    std::string areaId;
    std::string backdropId;
    std::string ldtkIid;
    int widthTiles = 0;
    int heightTiles = 0;
    int mapX = 0;
    int mapY = 0;
    bool isArena = false;
    bool isDark = false;
    int keyLightX = 0;
    int keyLightY = 0;
    Color8 keyLightColor{};
    int keyLightRadius = 1;
    // Multiplied over the painted backdrop, so rooms that share one
    // backdrop each get their own cast (white leaves it as painted).
    Color8 backdropTint{255, 255, 255, 255};
};

struct RoomLinkRow {
    std::string id;
    std::string roomId;
    LinkEdge edge = LinkEdge::Right;
    int spanFrom = 0;
    int spanTo = 0;
    std::string targetRoomId;
    std::string targetLinkId;
    std::string requiredAbilityId;
    int requiredBosses = 0;
    bool oneWay = false;
    // Added 23 Dec 2026: the far side is a planned room not built in this
    // slice. The exit is drawn shut with its requirement and never opens.
    bool sealed = false;
};

// ERD `abilities`: the three powers, in the order the world grants them.
struct AbilityRow {
    std::string id;
    std::string nameId;
    std::string nameEn;
    std::string classKey;   // AbilityFactory key: dash, double_jump, wall_cling
    int sortOrder = 0;
    std::string hintId;     // one line on the reward card
    // Added 25 Dec 2026: the hero starts with it (Lesat, so the first
    // boss can be dodged) instead of earning it from a boss.
    bool starting = false;
};

// Added 23 Dec 2026 (ERD `pickups`): a cache of Keping or a Jimat lying in a room.
enum class PickupKind : std::uint8_t { Shards, Charm };

struct PickupRow {
    std::string id;
    PickupKind kind = PickupKind::Shards;
    int amount = 0;          // Keping for a cache
    std::string nameId;      // shown when taken
    std::string nameEn;
};

struct SpawnRow {
    std::string id;
    std::string roomId;
    SpawnKind kind = SpawnKind::Enemy;
    std::string enemyTypeId;
    std::string bossId;
    std::string pickupId;
    float x = 0.0f;
    float y = 0.0f;
    Facing facing = Facing::Right;
    RespawnRule respawn = RespawnRule::OnRest;
    std::optional<int> patrolPx;
};

struct EnemyTypeRow {
    std::string id;
    std::string nameId;
    std::string nameEn;
    std::string spriteSet;
    int maxHp = 1;
    int contactDamage = 0;
    std::string attackId;
    Behavior behavior = Behavior::Patrol;
    float moveSpeed = 0.0f;
    int aggroRangePx = 0;
    float knockbackResist = 0.0f;
    int shardDrop = 0;
    int emberPerHit = 0;
    // Collision and hurt boxes, relative to the feet, facing right.
    Rect body{};
    Rect hurtbox{};
    int attackRangePx = 0;
    // Added 23 Dec 2026: what a blade hitting it sounds like ("flesh" or "armor").
    bool armored = false;
};

struct HitboxRow {
    std::string attackId;
    int idx = 0;
    int fromTick = 0;
    int toTick = 0;
    Rect box{};
};

struct AttackRow {
    std::string id;
    int startupTicks = 1;
    int activeTicks = 1;
    int recoveryTicks = 0;
    std::optional<int> cancelTick;
    int damage = 0;
    float knockbackX = 0.0f;
    float knockbackY = 0.0f;
    int hitStopTicks = 0;
    float shakeTrauma = 0.0f;
    Telegraph telegraph = Telegraph::None;
    std::string projectileSprite;
    bool deflectable = false;
    std::vector<HitboxRow> hitboxes;
};

// Boss tables (docs/ERD.md 3.1: bosses, boss_phases, boss_attacks).
struct BossRow {
    std::string id;
    std::string nameId;
    std::string nameEn;
    std::string titleId;   // one line under the name on the intro card
    std::string titleEn;
    std::string arenaRoomId;
    std::string spriteSet;
    int maxHp = 1;
    bool isMini = false;
    bool isFinal = false;
    std::string rewardAbilityId;
    int introTicks = 0;
    int shardReward = 0;
    // Added 23 Dec 2026: the fight's music (a staged asset path) and the
    // sound a blade makes on the boss.
    std::string musicTrack;
    bool armored = false;
};

struct PhaseRow {
    std::string id;
    std::string bossId;
    int phaseIndex = 1;
    int hpThresholdPct = 100;
    std::string backdropId;
    int staggerTicks = 60;
    float speedScale = 1.0f;
    std::string musicLayer;
    // Added 23 Dec 2026: the key light each phase sets (colour and strength).
    Color8 keyLightColor{0xC8, 0xD0, 0xE0, 0xFF};
    float keyLightScale = 1.0f;
};

struct BossAttackRow {
    std::string id;
    std::string phaseId;
    std::string attackId;
    int weight = 1;
    int minRangePx = 0;
    int maxRangePx = 9999;
    int cooldownTicks = 0;
    int punishTicks = 0;
    int maxRepeat = 2;
};

// Set dressing drawn in code (tents, lanterns, signposts). Not an ERD
// table: props have no behaviour and nothing refers to them.
struct PropRow {
    std::string kind;
    float x = 0.0f;
    float y = 0.0f;
    bool flip = false;
};

// While the hero's feet are inside `zone`, the camera eases by `look`:
// framing authored per room (a pit shown before the jump), not guessed.
struct CameraHintRow {
    Rect zone;
    Vec2 look;
};

// True for the tile characters the hero stands on and bumps into.
constexpr bool solidTile(char c) { return c == '#' || c == 'S' || c == 'L'; }

// A room as authored: its row, the collision grid and what is placed in it.
struct RoomData {
    RoomRow row;
    // One string per tile row: '#' earth, 'S' cut stone (ruined piers and
    // walls), 'L' a fallen log, '.' air, '^' thorns (air that hurts), 'F' a
    // false wall (drawn solid, walked through). '#', 'S' and 'L' collide.
    std::vector<std::string> tiles;
    std::vector<RoomLinkRow> links;
    std::vector<SpawnRow> spawns;
    std::vector<PropRow> props;
    std::vector<CameraHintRow> cameraHints;
};

}  // namespace ss
