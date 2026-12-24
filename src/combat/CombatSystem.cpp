#include "combat/CombatSystem.hpp"

#include <array>

#include "combat/HitStop.hpp"
#include "core/EventBus.hpp"
#include "core/Tuning.hpp"
#include "entities/Boss.hpp"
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

void CombatSystem::strikeBoss(Player& player, Boss& boss, const std::array<Rect, 4>& boxes, std::size_t n, TickContext& ctx) {
    Hitbox& swing = player.attackBox();
    if (!boss.vulnerable() || swing.registry().contains(boss.id())) return;
    Rect hurt = boss.hurtRect();
    for (std::size_t i = 0; i < n; ++i) {
        if (!boxes[i].overlaps(hurt)) continue;
        swing.registry().record(boss.id());
        const FrameData& f = *swing.frames();
        Vec2 point = contactPoint(boxes[i], hurt);
        float dir = sign(player.facing);
        HitResult r = boss.takeHit({player.id(), f.damage, 0.0f, 0.0f, point}, ctx);
        if (!r.landed) return;
        ++hits_;
        // Bosses do not flinch from a slash; Bara still builds as usual.
        player.onHitConfirmed(cb::kBossEmberPerHit, false, ctx);
        ctx.hitStop.request(cb::kBossHitStop);
        ctx.particles.hitSpark(point, dir, ctx.rng);
        ctx.bus.publish(HitEvent{player.id(), boss.id(), point, f.damage, r.killed, false, cb::kBossHitTrauma, boss.row().armored});
        return;
    }
}

bool CombatSystem::bossStrikes(Player& player, Boss& boss, TickContext& ctx) {
    Rect heroHurt = player.hurtRect();
    std::array<BossHazard, Boss::kMaxHazards> hz{};
    std::size_t m = boss.hazards(hz);
    int damage = 0;
    Vec2 point{};
    for (std::size_t i = 0; i < m && damage == 0; ++i) {
        if (!hz[i].box.overlaps(heroHurt)) continue;
        if (hz[i].bolt >= 0) {
            boss.burstBolt(hz[i].bolt, ctx);
        } else if (!boss.struck().record(player.id())) {
            continue;  // this blow already landed once
        }
        damage = hz[i].damage;
        point = contactPoint(hz[i].box, heroHurt);
    }
    if (damage == 0 && boss.harmfulOnContact() && boss.hurtRect().overlaps(heroHurt)) {
        damage = 1;
        point = contactPoint(boss.hurtRect(), heroHurt);
    }
    if (damage == 0) return false;
    float away = player.position().x >= boss.position().x ? 1.0f : -1.0f;
    HitResult r = player.takeHit({boss.id(), damage, away, 0.0f, point}, ctx);
    if (!r.landed) return false;
    ++hits_;
    ctx.hitStop.request(cb::kHurtHitStop);
    ctx.particles.hitSpark(point, -away, ctx.rng);
    ctx.bus.publish(HitEvent{boss.id(), player.id(), point, damage, r.killed, true, cb::kHurtTrauma});
    if (r.killed) ctx.bus.publish(DeathEvent{player.id(), player.position(), 0, true});
    return true;
}

void CombatSystem::resolve(Player& player, std::vector<std::unique_ptr<Entity>>& entities, TickContext& ctx) {
    hits_ = 0;
    std::array<Rect, 4> boxes{};

    // 1. The hero's swing.
    Hitbox& swing = player.attackBox();
    std::size_t n = swing.activeRects(player.position(), player.facing, boxes);
    if (n > 0) {
        const FrameData& f = *swing.frames();
        for (auto& ent : entities) {
            if (ent->kind() == Entity::Kind::Boss) {
                strikeBoss(player, static_cast<Boss&>(*ent), boxes, n, ctx);
                continue;
            }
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
                ctx.bus.publish(HitEvent{player.id(), enemy.id(), point, f.damage, r.killed, false, trauma, enemy.archetype().armored});
                break;
            }
        }
    }

    if (player.dead() || !player.hurtbox.vulnerable()) return;
    Rect heroHurt = player.hurtRect();

    // 2. Boss blows, bolts and thorns.
    for (auto& ent : entities)
        if (ent->kind() == Entity::Kind::Boss && bossStrikes(player, static_cast<Boss&>(*ent), ctx)) return;

    // 3. Monster swings, then 4. bodies touching the hero.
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
