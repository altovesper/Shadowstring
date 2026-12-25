#pragma once

#include <array>
#include <vector>

#include "components/HitRegistry.hpp"
#include "data/Rows.hpp"
#include "entities/Actor.hpp"
#include "entities/ShadowStrings.hpp"
#include "fsm/BossPhase.hpp"
#include "fsm/StateMachine.hpp"

struct Texture;
typedef struct Texture Texture2D;

namespace ss {

enum class BossStateId : std::uint8_t { Dormant, Intro, Idle, Attack, Stagger, Defeated, Count };

// A hazard the boss has put into the world this tick: a bolt, a thorn, the
// blink burst or the sweep. CombatSystem tests each against the hero.
struct BossHazard {
    Rect box{};
    int damage = 1;
    int bolt = -1;  // index of the bolt to burst on contact, -1 for the rest
};

// A boss: an Actor driven by data rows (bosses, boss_phases, boss_attacks)
// through a small state machine, hung from one shadow string per phase.
// Losing a phase's share of health cuts that phase's string.
class Boss final : public Actor {
public:
    static constexpr std::size_t kMaxBolts = 12;
    static constexpr std::size_t kMaxThorns = 3;
    static constexpr std::size_t kMaxHazards = kMaxBolts + kMaxThorns + 4;

    Boss(const BossRow& row, std::vector<BossPhase> phases, const AnimSet* anims, const SpawnRow& spawn);

    void act(TickContext& ctx) override;
    void move(TickContext& ctx) override;
    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;
    // The telegraph shadow that grows on the backdrop, drawn behind the tiles.
    void drawBackground(RenderContext& rc) const;
    // Floor glow, thorns and bolts, drawn after the actors.
    void drawEffects(RenderContext& rc) const;

    // Fight flow, driven by WorldSim.
    void engage(bool firstMeeting);
    void skipIntro() {
        if (inIntro()) fsm_.change(*this, BossStateId::Idle);
    }
    void vanish() { alive_ = false; }
    bool engaged() const { return fsm_.current() != BossStateId::Dormant; }
    bool inIntro() const { return fsm_.current() == BossStateId::Intro; }
    int introTicks() const { return introLength_; }
    // The intro first lowers the puppet to the floor, then shows its name.
    int lowerTicks() const { return introLength_ * 9 / 20; }
    int stateTicks() const { return fsm_.ticksInState(); }
    bool defeated() const { return fsm_.current() == BossStateId::Defeated; }
    bool rewardReady() const { return defeated() && deathTicks_ >= kRewardDelay; }
    BossStateId state() const { return fsm_.current(); }
    const char* stateName() const { return fsm_.currentName(); }

    // Combat hooks.
    bool vulnerable() const;
    bool harmfulOnContact() const;
    std::size_t hazards(std::array<BossHazard, kMaxHazards>& out) const;
    void burstBolt(int index, TickContext& ctx);
    HitRegistry& struck() { return struck_; }

    // Read by the HUD, the intro card and tests.
    const BossRow& row() const { return row_; }
    std::size_t phaseIndex() const { return phase_; }  // 0-based
    std::size_t phaseCount() const { return phases_.size(); }
    const BossPhase& phase() const { return phases_[phase_]; }
    const std::vector<BossPhase>& phases() const { return phases_; }
    const ShadowStrings& strings() const { return strings_; }
    const BossAttackDef* currentAttack() const { return attack_; }
    int attackTick() const { return attackTick_; }
    int telegraphLength() const { return attack_ != nullptr ? attack_->startup : 0; }
    float hpFraction() const { return static_cast<float>(health.current) / static_cast<float>(health.max); }
    int attacksStarted() const { return attacksStarted_; }

    // Developer shortcut (--dev, F6): take the damage that ends this phase.
    void devEndPhase(TickContext& ctx);
    void setBoltSheet(const Texture2D* sheet) { boltSheet_ = sheet; }

    // --- used by the state classes (fsm/BossStates.cpp) ---
    TickContext& ctx() const { return *ctx_; }
    bool hasCtx() const { return ctx_ != nullptr; }
    static constexpr int kRewardDelay = 200;
    const BossAttackDef* attack_ = nullptr;
    int attackTick_ = 0;
    int attacksStarted_ = 0;
    int idleTicks_ = 0;
    float standoff_ = 80.0f;     // the range the boss drifts to between attacks
    int deathTicks_ = 0;
    int staggerTicks_ = 0;
    int introLength_ = 300;
    float hang_ = 0.0f;          // px the puppet hangs above the floor (dormant, then lowered)
    float fade_ = 1.0f;          // blink: fades out, then reappears at the mark
    float blinkTargetX_ = 0.0f;
    float hoistFromX_ = 0.0f;
    float hoistTargetX_ = 0.0f;
    bool blinked_ = false;
    float floorY_ = 0.0f;
    int lastAttack_ = -1;
    int repeatCount_ = 0;
    std::vector<int> cooldowns_;
    void facePlayer();
    void applyGravity();
    void walkToward(float targetX, float speed);
    bool pickAttack();
    void beginAttack(int index);
    void tickAttack();
    void endAttack();
    void spawnBolts();
    void layThorns();
    float distanceToPlayer() const;

protected:
    void apply(const Command&) override {}
    void onHit(const HitInfo& hit, TickContext& ctx) override;

private:
    struct Bolt {
        bool live = false;
        Vec2 pos{};
        Vec2 prev{};
        Vec2 vel{};
        int age = 0;
        int burst = -1;  // ticks since it burst, -1 while flying
    };
    struct Thorn {
        float x = 0.0f;
        bool armed = false;
    };

    std::array<Vec2, ShadowStrings::kMaxStrings> hooks() const;
    std::size_t phaseForHealth() const;
    void advancePhase(TickContext& ctx);
    void tickBolts(TickContext& ctx);

    const BossRow& row_;
    std::vector<BossPhase> phases_;
    std::size_t phase_ = 0;
    StateMachine<Boss, BossStateId, static_cast<std::size_t>(BossStateId::Count)> fsm_;
    ShadowStrings strings_;
    HitRegistry struck_;
    std::array<Bolt, kMaxBolts> bolts_{};
    std::array<Thorn, kMaxThorns> thorns_{};
    const Texture2D* boltSheet_ = nullptr;
    TickContext* ctx_ = nullptr;
    float time_ = 0.0f;
    float arenaLeft_ = 24.0f;
    float arenaRight_ = 456.0f;

};

}  // namespace ss
