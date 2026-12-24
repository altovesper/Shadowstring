#pragma once

#include <cstdint>

namespace ss {

class Player;

enum class AbilityId : std::uint8_t { Dash, DoubleJump, WallCling };

// A power the hero earns from a boss. Owned by the hero's AbilitySet and
// composed in, rather than inherited (there is no PlayerWithDash).
class Ability {
public:
    virtual ~Ability() = default;
    virtual AbilityId id() const = 0;
    virtual void tick(Player&) {}
    virtual void onLand(Player&) {}
};

}  // namespace ss
