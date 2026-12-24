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

enum class SpawnKind : std::uint8_t { Enemy, Boss, Pickup, Campfire, Hazard };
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

// A room as authored: its row, the collision grid and what is placed in it.
struct RoomData {
    RoomRow row;
    std::vector<std::string> tiles;  // one string per tile row, '#' solid, '.' air
    std::vector<RoomLinkRow> links;
    std::vector<SpawnRow> spawns;
};

}  // namespace ss
