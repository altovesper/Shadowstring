#pragma once

#include <cstdint>
#include <variant>

#include "core/EntityId.hpp"
#include "core/Math.hpp"

namespace ss {

struct HitEvent {
    EntityId attacker;
    EntityId target;
    Vec2 point;
    int damage = 0;
    bool killed = false;
    bool targetIsPlayer = false;
    float trauma = 0.0f;
    bool armored = false;  // the blade met armour or a ward, not flesh
};

struct DeathEvent {
    EntityId id;
    Vec2 at;
    int shards = 0;
    bool isPlayer = false;
};

struct EmberChanged {
    int ember = 0;
    int delta = 0;
};

struct PlayerHealed {
    int hp = 0;
};

// A shadow string snapped: the boss enters `phase` (1-based).
struct BossPhaseChanged {
    int phase = 1;
    Vec2 at{};
};

struct BossDefeated {
    Vec2 at{};
};

struct AbilityGranted {
    std::uint8_t ability = 0;  // AbilityId
};

struct ShadeRecovered {
    int shards = 0;
    Vec2 at{};
};

// The hero knelt at a fire: healed, Bara full, the area's monsters back.
struct CampfireRested {
    Vec2 at{};
};

struct PickupCollected {
    int shards = 0;
    bool charm = false;
    Vec2 at{};
};

// The hero's body did something audible. Footsteps are published on the
// run clip's contact frames, so sound and animation stay in step.
struct PlayerMoved {
    enum class Kind : std::uint8_t { Jump, Land, Dash, Swing, Step };
    Kind kind = Kind::Step;
    Vec2 at{};
    float strength = 1.0f;  // landing: how hard, 0..1
};

// Something in the room changed that the player should hear.
struct WorldCue {
    enum class Kind : std::uint8_t { GateSealed, GateOpened, CampfireLit, StringStrain, Purchase, Denied };
    Kind kind = Kind::GateSealed;
    Vec2 at{};
};

using GameEvent = std::variant<HitEvent, DeathEvent, EmberChanged, PlayerHealed, BossPhaseChanged, BossDefeated,
                               AbilityGranted, ShadeRecovered, CampfireRested, PickupCollected, PlayerMoved, WorldCue>;

enum class EventKind : std::uint8_t {
    Hit,
    Death,
    EmberChanged,
    PlayerHealed,
    BossPhaseChanged,
    BossDefeated,
    AbilityGranted,
    ShadeRecovered,
    CampfireRested,
    PickupCollected,
    PlayerMoved,
    WorldCue,
    Count
};

static_assert(std::variant_size_v<GameEvent> == static_cast<std::size_t>(EventKind::Count), "EventKind must list every event");

constexpr EventKind kindOf(const GameEvent& e) { return static_cast<EventKind>(e.index()); }

}  // namespace ss
