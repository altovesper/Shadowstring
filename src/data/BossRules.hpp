#pragma once

#include <cmath>
#include <string>

#include "data/Rows.hpp"

// Fairness rules for boss attacks (docs/FONDASI.md section 4, docs/ERD.md
// rule R8). Shared by the content validator, the boss at run time and the
// tests, so the number a player sees is the number that was checked.
namespace ss::boss_rules {

inline constexpr int kMinTelegraphFirstPhase = 36;  // 300 ms
inline constexpr int kMinTelegraphLaterPhase = 24;  // 200 ms
inline constexpr int kMinPunishTicks = 30;          // 250 ms: one slash plus reaction time

// Phase speed shortens the wind-up only; recovery is never sped up.
inline int scaledStartup(int startupTicks, float speedScale) {
    return static_cast<int>(std::floor(static_cast<float>(startupTicks) / speedScale + 1e-4f));
}

inline int minTelegraph(int phaseIndex) {
    return phaseIndex <= 1 ? kMinTelegraphFirstPhase : kMinTelegraphLaterPhase;
}

inline int punishWindow(const AttackRow& attack, const BossAttackRow& use) {
    return attack.recoveryTicks + use.punishTicks;
}

// Empty when the attack is fair in this phase; otherwise the reason.
inline std::string check(const PhaseRow& phase, const BossAttackRow& use, const AttackRow& attack) {
    if (attack.telegraph == Telegraph::None) return "the attack has no telegraph";
    int tele = scaledStartup(attack.startupTicks, phase.speedScale);
    if (tele < minTelegraph(phase.phaseIndex))
        return "telegraph is " + std::to_string(tele) + " ticks after the phase speed, below the minimum of " +
               std::to_string(minTelegraph(phase.phaseIndex));
    int punish = punishWindow(attack, use);
    if (punish < kMinPunishTicks)
        return "punish window is " + std::to_string(punish) + " ticks (recovery + punish_ticks), below " +
               std::to_string(kMinPunishTicks);
    return {};
}

}  // namespace ss::boss_rules
