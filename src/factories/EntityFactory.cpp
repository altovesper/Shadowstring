#include "factories/EntityFactory.hpp"

#include "controllers/AiController.hpp"
#include "data/ContentDb.hpp"
#include "entities/Campfire.hpp"
#include "entities/Enemy.hpp"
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
        enemy->setController(std::make_unique<AiController>());
        return enemy;
    });
    registerKind(SpawnKind::Campfire, [](const SpawnRow& row) -> std::unique_ptr<Entity> {
        return std::make_unique<Campfire>(Vec2{row.x, row.y});
    });
}

std::unique_ptr<Entity> EntityFactory::create(const SpawnRow& row) const {
    const Creator& c = creators_[static_cast<std::size_t>(row.kind)];
    if (!c) return nullptr;  // kinds this build does not place yet (boss, pickup, hazard)
    return c(row);
}

}  // namespace ss
