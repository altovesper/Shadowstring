#pragma once

#include <cstdint>

#include "core/Math.hpp"

namespace ss {

class Tilemap;
class EventBus;
class ParticleSystem;
class HitStop;
class Rng;
class Player;
class SpriteShader;
struct Settings;

// Everything an entity may touch during one tick, passed down instead of
// globals. Borrowed references only; nothing keeps them past the tick.
struct TickContext {
    const Tilemap& tiles;
    EventBus& bus;
    ParticleSystem& particles;
    HitStop& hitStop;
    Rng& rng;
    const Settings& settings;
    Player* player = nullptr;
    std::uint64_t tick = 0;
    float dt = 1.0f / 120.0f;
};

struct RenderContext {
    Vec2 origin{};  // camera top-left in world pixels, already rounded
    float alpha = 0.0f;
    SpriteShader& shader;
    const Settings& settings;
    std::uint64_t tick = 0;
};

}  // namespace ss
