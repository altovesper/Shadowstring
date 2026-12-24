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

using GameEvent = std::variant<HitEvent, DeathEvent, EmberChanged, PlayerHealed>;

enum class EventKind : std::uint8_t { Hit, Death, EmberChanged, PlayerHealed, Count };

constexpr EventKind kindOf(const GameEvent& e) { return static_cast<EventKind>(e.index()); }

}  // namespace ss
