#pragma once

#include "entities/Enemy.hpp"

namespace ss {

using EnemyFsm = StateMachine<Enemy, EnemyStateId, static_cast<std::size_t>(EnemyStateId::Count)>;

// Patrol, Chase, Windup (telegraph), Strike, Recover, Hurt, Dead.
void installEnemyStates(EnemyFsm& fsm);

}  // namespace ss
