#pragma once

#include <cstdint>

#include "core/Math.hpp"
#include "core/Palette.hpp"
#include "core/Random.hpp"
#include "fx/ObjectPool.hpp"

struct Texture;
typedef struct Texture Texture2D;

namespace ss {

class SpriteShader;

struct Particle {
    enum class Kind : std::uint8_t { Pixel, Mote, Sprite, Afterimage, Flame };
    Kind kind = Kind::Pixel;
    Vec2 pos{};
    Vec2 prev{};
    Vec2 vel{};
    float gravity = 0.0f;
    float drag = 0.0f;
    int age = 0;
    int life = 30;
    palette::Rgba color = palette::Bone;
    std::uint8_t size = 1;
    bool additive = false;
    float phase = 0.0f;
    // Sprite and afterimage frames.
    const Texture2D* texture = nullptr;
    Rect src{};
    int frames = 1;
    int ticksPerFrame = 2;
    bool flip = false;
    bool rowStrip = false;  // frames laid left to right instead of top to bottom
    float tintMix = 0.0f;
    Vec2 pivot{};
};

struct EffectSheets {
    const Texture2D* spark = nullptr;   // pimen Battle Effects, effect 2
    const Texture2D* slash = nullptr;   // pimen Battle Effects, effect 3
    const Texture2D* smoke = nullptr;   // Smoke Puff
};

// All short-lived effects: hit sparks, dust, light motes, afterimages,
// campfire flames. Backed by a 512 slot pool (docs/ART_DIRECTION.md 8).
class ParticleSystem {
public:
    static constexpr std::size_t kCapacity = 512;

    void setSheets(EffectSheets sheets) { sheets_ = sheets; }
    void clear() {
        pool_.clear();
        motes_ = 0;
    }
    void tick(float dt);
    void draw(Vec2 origin, float alpha, SpriteShader& shader, bool additivePass) const;
    std::size_t live() const { return pool_.liveCount(); }
    std::size_t motes() const { return motes_; }

    void hitSpark(Vec2 at, float dirX, Rng& rng);
    void dust(Vec2 feet, float dirX, Rng& rng, int count = 6);
    void smokePuff(Vec2 at, bool flip);
    void deathBurst(Vec2 center, Rng& rng);
    void shards(Vec2 at, int count, Rng& rng);
    void mote(Vec2 at, Rng& rng);
    void flame(Vec2 at, Rng& rng);
    void afterimage(const Texture2D* texture, Rect src, Vec2 feet, Vec2 pivot, bool flip);

private:
    Particle* spawn(Particle::Kind kind, Vec2 at);
    ObjectPool<Particle, kCapacity> pool_;
    EffectSheets sheets_{};
    std::size_t motes_ = 0;
};

}  // namespace ss
