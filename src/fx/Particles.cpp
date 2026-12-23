#include "fx/Particles.hpp"

#include <cmath>

#include "raylib.h"
#include "render/SpriteShader.hpp"

namespace ss {
namespace {

Color toColor(palette::Rgba c, float alpha = 1.0f) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * c.a)};
}

palette::Rgba blend(palette::Rgba a, palette::Rgba b, float t) {
    auto ch = [t](std::uint8_t x, std::uint8_t y) { return static_cast<std::uint8_t>(lerp(x, y, t)); };
    return {ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a)};
}

}  // namespace

Particle* ParticleSystem::spawn(Particle::Kind kind, Vec2 at) {
    Particle* p = pool_.acquire();
    if (p == nullptr) return nullptr;
    p->kind = kind;
    p->pos = at;
    p->prev = at;
    if (kind == Particle::Kind::Mote) ++motes_;
    return p;
}

void ParticleSystem::tick(float dt) {
    pool_.forEachLive([&](Particle& p) {
        p.prev = p.pos;
        p.vel.y += p.gravity * dt;
        if (p.drag > 0.0f) p.vel = p.vel * std::max(0.0f, 1.0f - p.drag * dt);
        p.pos += p.vel * dt;
        if (p.kind == Particle::Kind::Mote) p.pos.x += std::sin(p.phase + static_cast<float>(p.age) * 0.03f) * 0.08f;
        if (++p.age >= p.life) {
            if (p.kind == Particle::Kind::Mote) --motes_;
            pool_.release(&p);
        }
    });
}

void ParticleSystem::draw(Vec2 origin, float alpha, SpriteShader& shader, bool additivePass) const {
    pool_.forEachLive([&](const Particle& p) {
        if (p.additive != additivePass) return;
        Vec2 at = lerp(p.prev, p.pos, alpha) - origin;
        float t = static_cast<float>(p.age) / static_cast<float>(std::max(1, p.life));
        switch (p.kind) {
            case Particle::Kind::Pixel: {
                float a = 1.0f - t * t;
                DrawRectangle(static_cast<int>(roundPx(at.x)), static_cast<int>(roundPx(at.y)), p.size, p.size,
                              toColor(p.color, a));
                break;
            }
            case Particle::Kind::Mote: {
                // Fade in, hold, fade out, with a slow shimmer.
                float a = std::min({t * 4.0f, 1.0f, (1.0f - t) * 3.0f}) *
                          (0.55f + 0.45f * std::sin(p.phase + static_cast<float>(p.age) * 0.11f));
                DrawRectangle(static_cast<int>(roundPx(at.x)), static_cast<int>(roundPx(at.y)), p.size, p.size,
                              toColor(p.color, a));
                break;
            }
            case Particle::Kind::Flame: {
                palette::Rgba c = t < 0.35f ? blend(palette::Lamp, palette::Ember, t / 0.35f)
                                            : blend(palette::Ember, palette::EmberDeep, (t - 0.35f) / 0.65f);
                DrawRectangle(static_cast<int>(roundPx(at.x)), static_cast<int>(roundPx(at.y)), p.size, p.size,
                              toColor(c, 1.0f - t));
                break;
            }
            case Particle::Kind::Sprite: {
                if (p.texture == nullptr) break;
                int frame = std::min(p.frames - 1, p.age / std::max(1, p.ticksPerFrame));
                auto f = static_cast<float>(frame);
                Rectangle src{p.src.x + (p.rowStrip ? p.src.w * f : 0.0f), p.src.y + (p.rowStrip ? 0.0f : p.src.h * f),
                              p.flip ? -p.src.w : p.src.w, p.src.h};
                if (p.tintMix > 0.0f) shader.apply({.mix = p.tintMix, .mixColor = p.color});
                DrawTextureRec(*p.texture, src, {roundPx(at.x - p.src.w * 0.5f), roundPx(at.y - p.src.h * 0.5f)},
                               toColor(palette::Bone, 1.0f));
                if (p.tintMix > 0.0f) shader.reset();
                break;
            }
            case Particle::Kind::Afterimage: {
                if (p.texture == nullptr) break;
                Rectangle src{p.src.x, p.src.y, p.flip ? -p.src.w : p.src.w, p.src.h};
                float pivotX = p.flip ? p.src.w - p.pivot.x : p.pivot.x;
                shader.apply({.mix = 1.0f, .mixColor = p.color});
                DrawTextureRec(*p.texture, src, {roundPx(at.x - pivotX), roundPx(at.y - p.pivot.y)},
                               Color{255, 255, 255, static_cast<unsigned char>(150.0f * (1.0f - t))});
                shader.reset();
                break;
            }
        }
    });
}

void ParticleSystem::hitSpark(Vec2 at, float dirX, Rng& rng) {
    if (Particle* p = spawn(Particle::Kind::Sprite, at)) {
        p->texture = sheets_.spark;
        p->src = {0, 0, 64, 32};
        p->frames = 4;
        p->ticksPerFrame = 3;
        p->life = 12;
        p->flip = dirX < 0.0f;
        p->tintMix = 0.55f;
        p->color = palette::Lamp;
    }
    // Six chips thrown in a 50 degree cone away from the swing.
    for (int i = 0; i < 6; ++i) {
        if (Particle* p = spawn(Particle::Kind::Pixel, at)) {
            float angle = rng.range(-0.44f, 0.44f) + (dirX < 0.0f ? 3.14159f : 0.0f);
            float speed = rng.range(90.0f, 190.0f);
            p->vel = {std::cos(angle) * speed, std::sin(angle) * speed - 40.0f};
            p->gravity = 420.0f;
            p->drag = 4.0f;
            p->life = rng.range(10, 16);
            p->color = (i & 1) ? palette::Ember : palette::Bone;
            p->size = static_cast<std::uint8_t>(i < 2 ? 2 : 1);
        }
    }
}

void ParticleSystem::dust(Vec2 feet, float dirX, Rng& rng, int count) {
    for (int i = 0; i < count; ++i) {
        if (Particle* p = spawn(Particle::Kind::Pixel, feet + Vec2{rng.range(-6.0f, 6.0f), -1.0f})) {
            float side = dirX != 0.0f ? -dirX : (i & 1 ? 1.0f : -1.0f);
            p->vel = {side * rng.range(20.0f, 60.0f), rng.range(-30.0f, -8.0f)};
            p->drag = 5.0f;
            p->gravity = 30.0f;
            p->life = rng.range(14, 26);
            p->color = palette::withAlpha(palette::Mist, 200);
            p->size = static_cast<std::uint8_t>(rng.range(1, 2));
        }
    }
}

void ParticleSystem::smokePuff(Vec2 at, bool flip) {
    if (Particle* p = spawn(Particle::Kind::Sprite, at)) {
        p->texture = sheets_.smoke;
        p->src = {0, 0, 32, 32};
        p->frames = 7;
        p->rowStrip = true;
        p->ticksPerFrame = 3;
        p->life = 21;
        p->flip = flip;
        p->tintMix = 0.75f;
        p->color = palette::Mist;
    }
}

void ParticleSystem::deathBurst(Vec2 center, Rng& rng) {
    for (int i = 0; i < 12; ++i) {
        if (Particle* p = spawn(Particle::Kind::Pixel, center + Vec2{rng.range(-8.0f, 8.0f), rng.range(-10.0f, 10.0f)})) {
            p->vel = {rng.range(-70.0f, 70.0f), rng.range(-150.0f, -40.0f)};
            p->gravity = 520.0f;
            p->life = rng.range(26, 42);
            p->color = (i % 3 == 0) ? palette::Mist : palette::Ink;
            p->size = 2;
        }
    }
}

void ParticleSystem::shards(Vec2 at, int count, Rng& rng) {
    for (int i = 0; i < count; ++i) {
        if (Particle* p = spawn(Particle::Kind::Pixel, at)) {
            p->vel = {rng.range(-90.0f, 90.0f), rng.range(-210.0f, -110.0f)};
            p->gravity = 640.0f;
            p->drag = 1.0f;
            p->life = rng.range(34, 50);
            p->color = palette::Coin;
            p->size = 2;
        }
    }
}

void ParticleSystem::mote(Vec2 at, Rng& rng) {
    if (Particle* p = spawn(Particle::Kind::Mote, at)) {
        p->vel = {rng.range(-3.0f, 3.0f), rng.range(-9.0f, -3.0f)};
        p->life = rng.range(360, 720);
        p->phase = rng.range(0.0f, 6.28f);
        p->color = palette::withAlpha(palette::Lamp, 150);
        p->additive = true;
        p->size = 1;
    }
}

void ParticleSystem::flame(Vec2 at, Rng& rng) {
    if (Particle* p = spawn(Particle::Kind::Flame, at + Vec2{rng.range(-5.0f, 5.0f), 0.0f})) {
        p->vel = {rng.range(-6.0f, 6.0f), rng.range(-46.0f, -22.0f)};
        p->life = rng.range(20, 40);
        p->additive = true;
        p->size = static_cast<std::uint8_t>(rng.range(1, 2));
    }
}

void ParticleSystem::afterimage(const Texture2D* texture, Rect src, Vec2 feet, Vec2 pivot, bool flip) {
    if (Particle* p = spawn(Particle::Kind::Afterimage, feet)) {
        p->texture = texture;
        p->src = src;
        p->pivot = pivot;
        p->flip = flip;
        p->life = 14;
        p->color = palette::Mist;
    }
}

}  // namespace ss
