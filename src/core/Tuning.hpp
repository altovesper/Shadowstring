#pragma once

// Game feel numbers from docs/FONDASI.md section 7. Every value here has a
// row in that document; change both together.
namespace ss::tuning {

inline constexpr int kTickRate = 120;
inline constexpr float kDt = 1.0f / static_cast<float>(kTickRate);

inline constexpr int kViewW = 480;
inline constexpr int kViewH = 270;
inline constexpr int kTile = 16;

namespace move {
inline constexpr float kRunSpeed = 150.0f;
inline constexpr float kGroundAccel = kRunSpeed / (6.0f * kDt);  // full speed in 6 ticks
inline constexpr float kGroundDecel = kRunSpeed / (4.0f * kDt);  // stop in 4 ticks
inline constexpr float kAirControl = 0.8f;
inline constexpr float kJumpVelocity = 330.0f;
inline constexpr float kGravityUp = 1100.0f;
inline constexpr float kGravityDown = 1760.0f;
inline constexpr float kApexSpeed = 40.0f;
inline constexpr float kApexGravityScale = 0.5f;
inline constexpr float kJumpCut = 0.45f;
inline constexpr float kMaxFall = 420.0f;
inline constexpr int kCoyoteTicks = 12;
inline constexpr int kJumpBufferTicks = 16;
inline constexpr int kAttackBufferTicks = 10;
inline constexpr int kDashBufferTicks = 8;
inline constexpr int kCornerCorrectionPx = 4;
inline constexpr float kDashSpeed = 360.0f;
inline constexpr int kDashTicks = 14;
inline constexpr int kDashCooldownTicks = 48;
inline constexpr int kLandTicks = 5;
}  // namespace move

namespace combat {
inline constexpr int kComboWindowTicks = 12;
inline constexpr float kRecoilGround = 90.0f;
inline constexpr float kPogoSpeed = 300.0f;  // upward bounce of a downward strike
inline constexpr int kKillHitStop = 10;
inline constexpr float kKillTrauma = 0.20f;
inline constexpr float kHitTrauma = 0.10f;
inline constexpr int kHurtHitStop = 10;
inline constexpr float kHurtTrauma = 0.35f;
inline constexpr float kHurtKnockX = 260.0f;
inline constexpr float kHurtKnockY = 200.0f;
inline constexpr int kHurtLockTicks = 18;
inline constexpr int kInvulnTicks = 120;
// Counted through hit-stop too, so the white flash lasts 2 to 3 drawn frames.
inline constexpr int kFlashTicks = 5;
inline constexpr int kKnockDecayTicks = 10;
inline constexpr int kPlayerMaxHp = 5;
inline constexpr int kEmberMax = 9;
inline constexpr int kHealTicks = 90;
inline constexpr int kHealCost = 3;
// Striking a boss (docs/FONDASI.md 7.4): a light stop, it does not flinch.
inline constexpr int kBossHitStop = 4;
inline constexpr float kBossHitTrauma = 0.08f;
inline constexpr int kBossEmberPerHit = 1;
}  // namespace combat

namespace camera {
inline constexpr float kDeadzoneW = 24.0f;
inline constexpr float kDeadzoneH = 40.0f;
inline constexpr float kLookahead = 40.0f;
inline constexpr float kLookaheadHalfLife = 0.120f;
inline constexpr float kFallLook = 48.0f;
inline constexpr float kFallLookSpeed = 300.0f;
inline constexpr int kFallLookTicks = 12;
inline constexpr float kShakeMaxPx = 6.0f;
inline constexpr float kShakeFrequency = 25.0f;
inline constexpr float kTraumaDecay = 1.8f;
}  // namespace camera

}  // namespace ss::tuning
