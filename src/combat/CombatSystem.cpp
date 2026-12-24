#include "combat/CombatSystem.hpp"

#include <array>

#include "combat/HitStop.hpp"
#include "core/EventBus.hpp"
#include "core/Tuning.hpp"
#include "entities/Enemy.hpp"
#include "entities/Player.hpp"
#include "fx/Particles.hpp"

namespace ss {

namespace cb = tuning::combat;

namespace {

Vec2 contactPoint(const Rect& a, const Rect& b) {
    float x0 = std::max(a.left(), b.left()), x1 = std::min(a.right(), b.right());
    float y0 = std::max(a.top(), b.top()), y1 = std::min(a.bottom(), b.bottom());
    return {(x0 + x1) * 0.5f, (y0 + y1) * 0.5f};
}

}  // namespace

void CombatSystem::resolve(Player& player, std::vector<std::unique_ptr<Entity>>& entities, TickContext& ctx) {
    hits_ = 0;
    std::array<Rect, 4> boxes{};

    // 1. The hero's swing.
    Hitbox& swing = player.attackBox();
    std::size_t n = swing.activeRects(player.position(), player.facing, boxes);
    if (n > 0) {
        const FrameData& f = *swing.frames();
        for (auto& ent : entities) {
            if (ent->kind() != Entity::Kind::Enemy || !ent->alive()) continue;
            auto& enemy = static_cast<Enemy&>(*ent);
            if (enemy.dying() || !enemy.hurtbox.vulnerable() || swing.registry().contains(enemy.id())) continue;
            Rect hurt = enemy.hurtRect();
            for (std::size_t i = 0; i < n; ++i) {
                if (!boxes[i].overlaps(hurt)) continue;
                swing.registry().record(enemy.id());
                Vec2 point = contactPoint(boxes[i], hurt);
                float dir = sign(player.facing);
                HitResult r = enemy.takeHit({player.id(), f.damage, dir * f.knockbackX, -f.knockbackY, point}, ctx);
                if (!r.landed) break;
                ++hits_;
                player.onHitConfirmed(enemy.archetype().emberPerHit, r.killed, ctx);
                if (r.killed) player.addShards(enemy.archetype().shardDrop);
                int stop = r.killed ? cb::kKillHitStop : f.hitStop;
                float trauma = r.killed ? cb::kKillTrauma : f.trauma;
                ctx.hitStop.request(stop);
                ctx.particles.hitSpark(point, dir, ctx.rng);
                ctx.bus.publish(HitEvent{player.id(), enemy.id(), point, f.damage, r.killed, false, trauma});
                break;
            }
        }
    }

    if (player.dead() || !player.hurtbox.vulnerable()) return;
    Rect heroHurt = player.hurtRect();

    // 2. Monster swings, then 3. bodies touching the hero.
    for (auto& ent : entities) {
        if (ent->kind() != Entity::Kind::Enemy || !ent->alive()) continue;
        auto& enemy = static_cast<Enemy&>(*ent);
        if (enemy.dying()) continue;
        int damage = 0;
        Vec2 point{};
        float trauma = cb::kHurtTrauma;
        std::size_t m = enemy.attackBox().activeRects(enemy.position(), enemy.facing, boxes);
        for (std::size_t i = 0; i < m && damage == 0; ++i) {
            if (boxes[i].overlaps(heroHurt) && enemy.attackBox().registry().record(player.id())) {
                damage = enemy.attackBox().frames()->damage;
                point = contactPoint(boxes[i], heroHurt);
            }
        }
        if (damage == 0 && enemy.harmfulOnContact() && enemy.hurtRect().overlaps(heroHurt)) {
            damage = enemy.archetype().contactDamage;
            point = contactPoint(enemy.hurtRect(), heroHurt);
        }
        if (damage == 0) continue;
        float away = player.position().x >= enemy.position().x ? 1.0f : -1.0f;
        HitResult r = player.takeHit({enemy.id(), damage, away, 0.0f, point}, ctx);
        if (!r.landed) continue;
        ++hits_;
        ctx.hitStop.request(cb::kHurtHitStop);
        ctx.particles.hitSpark(point, -away, ctx.rng);
        ctx.bus.publish(HitEvent{enemy.id(), player.id(), point, damage, r.killed, true, trauma});
        if (r.killed) ctx.bus.publish(DeathEvent{player.id(), player.position(), 0, true});
        return;  // one hurt per tick is enough; i-frames start now
    }
}

}  // namespace ss
