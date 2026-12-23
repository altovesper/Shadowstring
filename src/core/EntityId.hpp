#pragma once

#include <cstdint>

namespace ss {

// Entities refer to each other by id, never by pointer: a target can die
// between ticks, and a stale id simply stops resolving.
struct EntityId {
    std::uint32_t value = 0;
    constexpr bool valid() const { return value != 0; }
    constexpr bool operator==(const EntityId&) const = default;
};

enum class Team : std::uint8_t { Player, Enemy };

}  // namespace ss
