#pragma once

#include "entities/Player.hpp"

namespace ss {

using PlayerFsm = StateMachine<Player, PlayerStateId, static_cast<std::size_t>(PlayerStateId::Count)>;

// Builds the hero's state table: Idle, Run, Jump, Fall, Land, Attack,
// Dash, Heal, Hurt, Dead.
void installPlayerStates(PlayerFsm& fsm);

}  // namespace ss
