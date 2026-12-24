#pragma once

#include "components/Hitbox.hpp"
#include "data/Rows.hpp"
#include "entities/Actor.hpp"
#include "fsm/StateMachine.hpp"

namespace ss {

enum class EnemyStateId : std::uint8_t { Patrol, Chase, Windup, Strike, Recover, Hurt, Dead, Count };

struct EnemyIntent {
    float moveX = 0.0f;
    float moveY = 0.0f;  // flyers only
    bool hasTarget = false;
    bool attack = false;
};

// One monster. Its numbers come from a shared EnemyTypeRow (Type Object);
// its behaviour from the state table below and an AiController.
class Enemy final : public Actor {
public:
    Enemy(const EnemyTypeRow& archetype, const FrameData* attack, const AnimSet* anims, const SpawnRow& spawn);

    void act(TickContext& ctx) override;
    void move(TickContext& ctx) override;
    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;

    const EnemyTypeRow& archetype() const { return archetype_; }
    Hitbox& attackBox() { return attackBox_; }
    const Hitbox& attackBox() const { return attackBox_; }
    bool dying() const { return fsm_.current() == EnemyStateId::Dead; }
    bool harmfulOnContact() const;
    EnemyStateId state() const { return fsm_.current(); }
    const char* stateName() const { return fsm_.currentName(); }
    Vec2 home() const { return home_; }
    float patrolRange() const { return patrolPx_; }

    // --- used by the state classes (fsm/EnemyStates.cpp) ---
    TickContext& ctx() const { return *ctx_; }
    EnemyIntent intent_;
    const FrameData* attack_ = nullptr;
    float knockVx_ = 0.0f;
    int knockTicks_ = 0;
    int stunTicks_ = 0;
    int telegraphTicks_ = 0;
    int deathTicks_ = 0;
    void walk(float speedScale);
    void applyGravity();
    bool flyer() const { return archetype_.behavior == Behavior::Flyer; }
    // A flyer's dive: a straight line at the hero, set when the strike starts.
    void startDive();
    void facePlayer();
    void finishDeath();

protected:
    void apply(const Command& cmd) override;
    void onHit(const HitInfo& hit, TickContext& ctx) override;

private:
    const EnemyTypeRow& archetype_;
    StateMachine<Enemy, EnemyStateId, static_cast<std::size_t>(EnemyStateId::Count)> fsm_;
    Hitbox attackBox_{Team::Enemy};
    Vec2 home_{};
    float patrolPx_ = 48.0f;
    TickContext* ctx_ = nullptr;
};

}  // namespace ss
