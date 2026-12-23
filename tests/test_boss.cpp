#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include <nlohmann/json.hpp>

#include "TestWorld.hpp"
#include "abilities/Ability.hpp"
#include "data/BossRules.hpp"
#include "data/ContentDb.hpp"
#include "entities/Boss.hpp"

using namespace ss;
using json = nlohmann::json;

namespace {

AttackRow attackRow(int startup, int recovery, Telegraph telegraph) {
    AttackRow a;
    a.id = "attack.test";
    a.startupTicks = startup;
    a.activeTicks = 6;
    a.recoveryTicks = recovery;
    a.telegraph = telegraph;
    return a;
}

PhaseRow phaseRow(int index, float speed) {
    PhaseRow p;
    p.id = "phase.test." + std::to_string(index);
    p.phaseIndex = index;
    p.speedScale = speed;
    return p;
}

}  // namespace

// docs/FONDASI.md 4 and docs/ERD.md R8, applied to every attack every boss
// ships with, after its phase's speed: what the player sees is what passes.
TEST_CASE("every shipped boss attack keeps its telegraph and punish window") {
    const ContentDb& db = test::content();
    REQUIRE(!db.bosses().empty());
    int checked = 0;
    for (const auto& [bossId, boss] : db.bosses()) {
        std::vector<const PhaseRow*> phases = db.phasesOf(bossId);
        REQUIRE(phases.size() == 3u);
        for (const PhaseRow* p : phases) {
            std::vector<const BossAttackRow*> uses = db.attacksOf(p->id);
            CHECK(uses.size() >= 2u);
            for (const BossAttackRow* u : uses) {
                const AttackRow* a = db.attack(u->attackId);
                REQUIRE(a != nullptr);
                INFO(u->id);
                int telegraph = boss_rules::scaledStartup(a->startupTicks, p->speedScale);
                CHECK(a->telegraph != Telegraph::None);
                CHECK(telegraph >= (p->phaseIndex == 1 ? 36 : 24));
                CHECK(a->recoveryTicks + u->punishTicks >= 30);
                CHECK(boss_rules::check(*p, *u, *a).empty());
                ++checked;
            }
        }
    }
    CHECK(checked == 9);
}

TEST_CASE("the fairness rule rejects a short telegraph, a short punish window and no telegraph") {
    BossAttackRow use;
    use.punishTicks = 0;
    // 40 ticks at 1.4x is 28: fine after phase 1, too quick in phase 1.
    CHECK(boss_rules::check(phaseRow(2, 1.4f), use, attackRow(40, 36, Telegraph::Flash)).empty());
    CHECK(!boss_rules::check(phaseRow(1, 1.4f), use, attackRow(40, 36, Telegraph::Flash)).empty());
    CHECK(!boss_rules::check(phaseRow(3, 1.4f), use, attackRow(33, 36, Telegraph::Flash)).empty());  // 23 ticks
    CHECK(!boss_rules::check(phaseRow(1, 1.0f), use, attackRow(48, 20, Telegraph::Flash)).empty());  // 20 < 30
    use.punishTicks = 10;
    CHECK(boss_rules::check(phaseRow(1, 1.0f), use, attackRow(48, 20, Telegraph::Flash)).empty());
    CHECK(!boss_rules::check(phaseRow(1, 1.0f), use, attackRow(48, 40, Telegraph::None)).empty());
}

TEST_CASE("content validation refuses a boss phase that breaks the rules") {
    ContentDb db = test::content();
    json doc = {{"bosses", json::array()}, {"boss_phases", json::array()}, {"boss_attacks", json::array()}};
    // A second set of attacks for the shipped boss, too fast for phase 3.
    doc["boss_attacks"].push_back({{"id", "boss_attack.hexer.3.rushed"}, {"phase_id", "phase.hexer.3"},
                                   {"attack_id", "attack.goblin.slash"}, {"weight", 1}, {"min_range_px", 0},
                                   {"max_range_px", 100}, {"cooldown_ticks", 0}, {"punish_ticks", 0}, {"max_repeat", 1}});
    db.addBosses(doc);
    CHECK_THROWS_AS(db.validate(), ContentError);
}

TEST_CASE("a campfire waits within 1500 px of the arena door (rule R6)") {
    const ContentDb& db = test::content();
    const BossRow* boss = db.boss("boss.hexer");
    REQUIRE(boss != nullptr);
    const RoomData* arena = db.room(boss->arenaRoomId);
    REQUIRE(arena != nullptr);
    REQUIRE(!arena->links.empty());
    const RoomData* side = db.room(arena->links.front().targetRoomId);
    REQUIRE(side != nullptr);
    float door = static_cast<float>(side->row.widthTiles * 16);
    float best = 1e9f;
    for (const SpawnRow& s : side->spawns)
        if (s.kind == SpawnKind::Campfire) best = std::min(best, std::fabs(door - s.x));
    CHECK(best <= 1500.0f);
    CHECK(best / 150.0f <= 10.0f);  // under ten seconds at run speed
}

namespace {

// A plain bot: keep at sword's length, face the boss, swing, step out of
// thorns. The hero cannot die (the test is about the fight's flow).
struct FightLog {
    std::vector<int> phases;
    int defeats = 0;
    int abilities = 0;
    int earlyHazards = 0;
    std::vector<Subscription> subs;
};

void bindLog(test::World& w, FightLog& log) {
    log.subs.push_back(w.sim->bus().subscribe(EventKind::BossPhaseChanged, [&log](const GameEvent& e) {
        log.phases.push_back(std::get<BossPhaseChanged>(e).phase);
    }));
    log.subs.push_back(w.sim->bus().subscribe(EventKind::BossDefeated, [&log](const GameEvent&) { ++log.defeats; }));
    log.subs.push_back(w.sim->bus().subscribe(EventKind::AbilityGranted, [&log](const GameEvent&) { ++log.abilities; }));
}

InputFrame botInput(test::World& w, int tick) {
    InputFrame in;
    const Boss* boss = w.sim->boss();
    Vec2 hero = w.hero().position();
    if (boss == nullptr || boss->defeated()) {
        // Walk to whatever the boss left behind.
        for (const auto& e : w.sim->room().entities())
            if (e->kind() == Entity::Kind::Reward) in.moveX = e->position().x > hero.x ? 1.0f : -1.0f;
        if (w.sim->rewardCardTicks() > 100) in.confirmPressed = true;
        return in;
    }
    if (!boss->engaged()) {
        in.moveX = 1.0f;
        return in;
    }
    float dx = boss->position().x - hero.x;
    if (std::fabs(dx) > 34.0f) in.moveX = dx > 0.0f ? 1.0f : -1.0f;
    else if (std::fabs(dx) < 18.0f) in.moveX = dx > 0.0f ? -1.0f : 1.0f;
    in.attackPressed = tick % 14 == 0;
    return in;
}

}  // namespace

TEST_CASE("a scripted fight runs intro, three strings, defeat and the reward in order") {
    test::World w("room.wood_arena");
    FightLog log;
    bindLog(w, log);
    w.settle();
    REQUIRE(w.sim->boss() != nullptr);
    CHECK(!w.hero().abilities().has(AbilityId::Dash));  // Lesat is earned here (docs/FLOW.md)

    bool sawIntro = false, sawGate = false;
    int lastPhase = 0;
    int t = 0;
    for (; t < 120 * 240 && log.abilities == 0; ++t) {
        // Keep the hero standing: the test watches the boss, not the hero's skill.
        w.hero().health.current = w.hero().health.max;
        w.sim->tick(botInput(w, t));
        const Boss* boss = w.sim->boss();
        if (boss == nullptr) continue;
        sawIntro = sawIntro || boss->inIntro();
        sawGate = sawGate || w.sim->gateClosed();
        if (boss->phaseIndex() + 1 != static_cast<std::size_t>(lastPhase)) {
            // Phases only move forward, one at a time.
            CHECK(static_cast<int>(boss->phaseIndex()) + 1 >= lastPhase);
            lastPhase = static_cast<int>(boss->phaseIndex()) + 1;
        }
        // No blow lands before its telegraph has run its course.
        if (const BossAttackDef* a = boss->currentAttack()) {
            std::array<BossHazard, Boss::kMaxHazards> hz{};
            std::size_t n = boss->hazards(hz);
            for (std::size_t i = 0; i < n; ++i)
                if (hz[i].bolt < 0 && boss->attackTick() < a->startup) ++log.earlyHazards;
        }
    }
    MESSAGE("scripted fight to reward: " << t << " ticks (" << t / 120 << " s)");
    CHECK(sawIntro);
    CHECK(sawGate);
    CHECK(log.phases == std::vector<int>{2, 3});
    CHECK(log.defeats == 1);
    CHECK(log.earlyHazards == 0);
    CHECK(log.abilities == 1);
    CHECK(w.hero().abilities().has(AbilityId::Dash));
    CHECK(!w.sim->gateClosed());
    CHECK(w.sim->bossDefeated("boss.hexer"));
}

TEST_CASE("falling in the arena leaves a shade at the door that gives the Keping back") {
    test::World w("room.wood_arena");
    w.settle();
    w.hero().addShards(37);
    // Walk in until the fight starts, then stop defending.
    for (int t = 0; t < 120 * 60 && !w.hero().dead(); ++t) {
        InputFrame in;
        if (w.sim->boss() != nullptr && !w.sim->boss()->engaged()) in.moveX = 1.0f;
        w.sim->tick(in);
    }
    INFO("hero hp " << w.hero().health.current << " x " << w.hero().position().x << " boss "
                    << " attacks "
                    << (w.sim->boss() ? w.sim->boss()->attacksStarted() : -1) << " bx "
                    << (w.sim->boss() ? w.sim->boss()->position().x : 0.0f));
    REQUIRE(w.hero().dead());
    for (int t = 0; t < 400 && !w.sim->shade().has_value(); ++t) w.sim->tick({});
    REQUIRE(w.sim->shade().has_value());
    CHECK(w.sim->shade()->shards == 37);
    CHECK(w.sim->shade()->roomId == "room.wood_arena");
    CHECK(w.sim->shade()->at.x < 64.0f);  // inside the arena door
    CHECK(w.hero().shards() == 0);
    CHECK(w.sim->deaths() == 1);
}

TEST_CASE("the forest's right edge leads through a fade into the arena, and back") {
    test::World w;
    w.settle();
    int t = 0;
    for (; t < 120 * 60 && w.sim->roomId() != "room.wood_arena"; ++t) {
        w.hero().health.current = w.hero().health.max;
        InputFrame in;
        in.moveX = 1.0f;
        // Hop now and then, as a player would over the low steps.
        in.jumpPressed = in.jumpHeld = (t % 90) < 20;
        in.attackPressed = t % 20 == 0;
        w.sim->tick(in);
    }
    REQUIRE(w.sim->roomId() == "room.wood_arena");
    MESSAGE("walk from the start campfire to the arena: " << t / 120 << " s");
    CHECK(w.sim->fade() > 0.9f);  // arrives under the fade, which then lifts
    w.step({}, 40);
    CHECK(w.sim->fade() < 0.1f);
    CHECK(w.hero().position().x < 40.0f);
    // Before the door seals, the way back is open.
    for (int i = 0; i < 120 * 3 && w.sim->roomId() == "room.wood_arena"; ++i) {
        InputFrame in;
        in.moveX = -1.0f;
        w.sim->tick(in);
    }
    w.step({}, 20);
    CHECK(w.sim->roomId() == "room.wood_05");
    CHECK(w.hero().position().x > 1500.0f);
}

TEST_CASE("the boss keeps attacking when the hero hides against the door") {
    // Regression: pinned at the wall, the hero sat just inside the blink's
    // minimum range after two sweeps, and nothing else qualified.
    test::World w("room.wood_arena");
    w.settle();
    for (int t = 0; t < 120 * 30; ++t) {
        w.hero().health.current = w.hero().health.max;
        InputFrame in;
        const Boss* boss = w.sim->boss();
        if (boss != nullptr && !boss->engaged()) in.moveX = 1.0f;
        else in.moveX = -1.0f;  // back into the sealed door
        w.sim->tick(in);
    }
    REQUIRE(w.sim->boss() != nullptr);
    // About one attack every 2.5 s at worst (intro excluded).
    CHECK(w.sim->boss()->attacksStarted() >= 10);
}
