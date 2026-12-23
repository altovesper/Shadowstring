#pragma once

#include <cstdint>

#include "core/EntityId.hpp"
#include "core/Math.hpp"
#include "entities/TickContext.hpp"

namespace ss {

// Base of everything placed in a room. The tick is split into phases so
// the world can run them in a fixed order across all entities
// (docs/ARCHITECTURE.md section 5): controllers, state machines, physics,
// then combat, then settle (timers, animation).
class Entity {
public:
    enum class Kind : std::uint8_t { Player, Enemy, Campfire, Boss, Shade, Reward, Pickup, Shop };

    explicit Entity(Kind kind) : kind_(kind) {}
    virtual ~Entity() = default;
    Entity(const Entity&) = delete;
    Entity& operator=(const Entity&) = delete;

    Kind kind() const { return kind_; }
    EntityId id() const { return id_; }
    void setId(EntityId id) { id_ = id; }
    bool alive() const { return alive_; }

    virtual void think(TickContext&) {}
    virtual void act(TickContext&) {}
    virtual void move(TickContext&) {}
    virtual void settle(TickContext&) {}
    // Called instead of the phases above while hit-stop freezes the world:
    // only presentation timers (the hit flash) keep running.
    virtual void frozenTick() {}
    virtual void draw(RenderContext& rc) const = 0;
    virtual Rect bounds() const = 0;

    void storePrevious() { previousPosition_ = position_; }
    Vec2 position() const { return position_; }
    Vec2 renderPosition(float alpha) const { return lerp(previousPosition_, position_, alpha); }
    void teleport(Vec2 p) { position_ = previousPosition_ = p; }

protected:
    Vec2 position_{};
    Vec2 previousPosition_{};
    bool alive_ = true;

private:
    Kind kind_;
    EntityId id_{};
};

}  // namespace ss
