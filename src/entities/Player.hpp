#pragma once

#include <algorithm>

#include "abilities/AbilitySet.hpp"
#include "components/Hitbox.hpp"
#include "entities/Actor.hpp"
#include "fsm/StateMachine.hpp"

namespace ss {

class AttackLibrary;

enum class PlayerStateId : std::uint8_t { Idle, Run, Jump, Fall, Land, Attack, Dash, Heal, Hurt, Dead, Rest, Count };

// What the controller asked for, plus the input buffers that make timing
// forgiving (docs/FONDASI.md 7.1).
struct PlayerIntent {
    float moveX = 0.0f;
    float lookY = 0.0f;
    bool jumpHeld = false;
    bool healHeld = false;
    int jumpBuffer = 0;
    int attackBuffer = 0;
    int dashBuffer = 0;
};

struct PlayerAttacks {
    const FrameData* slash = nullptr;
    const FrameData* combo = nullptr;
    const FrameData* air = nullptr;
    const FrameData* finish = nullptr;  // third ground hit, the spin
    const FrameData* up = nullptr;      // hold up: the blade over the head
    const FrameData* down = nullptr;    // hold down in the air: bounces off what it hits
};

class Player final : public Actor {
public:
    Player(const AttackLibrary& attacks, const AnimSet* anims);

    void spawnAt(Vec2 feet, Facing f);

    void act(TickContext& ctx) override;
    void move(TickContext& ctx) override;
    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;

    // Combat hooks used by CombatSystem.
    void onHitConfirmed(int emberGain, bool killed, TickContext& ctx);
    Hitbox& attackBox() { return attackBox_; }
    const Hitbox& attackBox() const { return attackBox_; }

    // Read by the HUD, camera and debug overlay.
    PlayerStateId state() const { return fsm_.current(); }
    const char* stateName() const { return fsm_.currentName(); }
    int ember() const { return ember_; }
    int emberMax() const { return emberMax_; }
    int shards() const { return shards_; }
    void addShards(int n) { shards_ += n; }
    void setShards(int n) { shards_ = n; }
    void setEmber(int n) { ember_ = std::clamp(n, 0, emberMax_); }
    // Kneel at a campfire: health and Bara fill, the pose holds until rise().
    void rest();
    void rise();
    bool resting() const { return fsm_.current() == PlayerStateId::Rest; }
    // Hazards: lose one heart without the combat knockback.
    void takeHazardDamage(TickContext& ctx);
    int coyote() const { return coyote_; }
    const PlayerIntent& intent() const { return intent_; }
    bool dead() const { return fsm_.current() == PlayerStateId::Dead; }
    int deadTicks() const { return fsm_.current() == PlayerStateId::Dead ? fsm_.ticksInState() : 0; }
    int healProgress() const { return healTicks_; }
    AbilitySet& abilities() { return abilities_; }

    // --- used by the state classes (fsm/PlayerStates.cpp) ---
    TickContext& ctx() const { return *ctx_; }
    PlayerIntent intent_;
    PlayerAttacks attacks;
    int coyote_ = 0;
    int controlLock_ = 0;
    int comboWindow_ = 0;
    int healTicks_ = 0;
    int dashTicks_ = 0;
    bool dashPhased_ = false;  // the current Lesat stroke passes through blows
    bool jumpCut_ = false;
    bool landedThisTick_ = false;
    float fallSpeedAtLanding_ = 0.0f;

    void runControl(float accelScale, bool allowTurn = true);
    void applyGravity();
    bool canJump() const { return intent_.jumpBuffer > 0 && (body.grounded || coyote_ > 0); }
    bool wantsAttack() const { return intent_.attackBuffer > 0; }
    bool canDash() const;
    void consumeJump() { intent_.jumpBuffer = 0; coyote_ = 0; }
    // Spends a Lesat stroke; true when it is the phasing one.
    bool consumeDash();
    void spendEmberForHeal();
    // Shared transition checks for idle-like states, in priority order.
    PlayerStateId groundedActions(PlayerStateId self);

protected:
    void apply(const Command& cmd) override;
    void onHit(const HitInfo& hit, TickContext& ctx) override;

private:
    StateMachine<Player, PlayerStateId, static_cast<std::size_t>(PlayerStateId::Count)> fsm_;
    AbilitySet abilities_;
    Hitbox attackBox_{Team::Player};
    TickContext* ctx_ = nullptr;
    int ember_ = 0;
    int emberMax_ = 9;
    int shards_ = 0;
    int afterimageTick_ = 0;
};

}  // namespace ss
