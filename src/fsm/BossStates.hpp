#pragma once

#include "entities/Boss.hpp"

namespace ss {

using BossFsm = StateMachine<Boss, BossStateId, static_cast<std::size_t>(BossStateId::Count)>;
void installBossStates(BossFsm& fsm);

}  // namespace ss
