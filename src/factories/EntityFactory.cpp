#include "factories/EntityFactory.hpp"

#include "controllers/AiController.hpp"
#include "data/ContentDb.hpp"
#include "data/BossRules.hpp"
#include "entities/Boss.hpp"
#include "entities/Campfire.hpp"
#include "entities/Enemy.hpp"
#include "entities/Pickup.hpp"
#include "factories/AttackLibrary.hpp"
#include "factories/SpriteLibrary.hpp"

namespace ss {

EntityFactory::EntityFactory(const ContentDb& db, const AttackLibrary& attacks, const SpriteLibrary* sprites) {
    registerKind(SpawnKind::Enemy, [&db, &attacks, sprites](const SpawnRow& row) -> std::unique_ptr<Entity> {
        const EnemyTypeRow* type = db.enemyType(row.enemyTypeId);
        if (type == nullptr) throw ContentError("entity_spawns row '" + row.id + "': unknown enemy type");
        const FrameData* attack = type->attackId.empty() ? nullptr : &attacks.get(type->attackId);
        const AnimSet* anims = sprites != nullptr ? sprites->find(type->spriteSet) : nullptr;
        auto enemy = std::make_unique<Enemy>(*type, attack, anims, row);
        if (type->behavior == Behavior::Flyer) enemy->setController(std::make_unique<FlyerController>());
        else enemy->setController(std::make_unique<AiController>());
        return enemy;
    });
    registerKind(SpawnKind::Campfire, [](const SpawnRow& row) -> std::unique_ptr<Entity> {
        return std::make_unique<Campfire>(Vec2{row.x, row.y}, row.id);
    });
    registerKind(SpawnKind::Pickup, [&db](const SpawnRow& row) -> std::unique_ptr<Entity> {
        const PickupRow* p = db.pickup(row.pickupId);
        if (p == nullptr) throw ContentError("entity_spawns row '" + row.id + "': unknown pickup");
        return std::make_unique<Pickup>(*p, row.id, Vec2{row.x, row.y});
    });
    registerKind(SpawnKind::Shop, [](const SpawnRow& row) -> std::unique_ptr<Entity> {
        return std::make_unique<Stall>(Vec2{row.x, row.y});
    });
    registerKind(SpawnKind::Boss, [&db, &attacks, sprites](const SpawnRow& row) -> std::unique_ptr<Entity> {
        const BossRow* boss = db.boss(row.bossId);
        if (boss == nullptr) throw ContentError("entity_spawns row '" + row.id + "': unknown boss");
        std::vector<BossPhase> phases;
        for (const PhaseRow* p : db.phasesOf(boss->id)) {
            BossPhase phase{p, {}};
            for (const BossAttackRow* use : db.attacksOf(p->id)) {
                BossAttackDef def;
                def.use = use;
                def.frames = &attacks.get(use->attackId);
                def.move = bossMoveFor(use->attackId);
                def.startup = boss_rules::scaledStartup(def.frames->startup, p->speedScale);
                def.recover = def.frames->recovery + use->punishTicks;
                phase.attacks.push_back(def);
            }
            phases.push_back(std::move(phase));
        }
        const AnimSet* anims = sprites != nullptr ? sprites->find(boss->spriteSet) : nullptr;
        auto b = std::make_unique<Boss>(*boss, std::move(phases), anims, row);
        if (sprites != nullptr) b->setBoltSheet(sprites->texture("luizmelo.evil_wizard_3.bolt"));
        return b;
    });
}

std::unique_ptr<Entity> EntityFactory::create(const SpawnRow& row) const {
    const Creator& c = creators_[static_cast<std::size_t>(row.kind)];
    if (!c) return nullptr;  // kinds this build does not place yet (boss, pickup, hazard)
    return c(row);
}

}  // namespace ss
