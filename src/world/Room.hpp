#pragma once

#include <memory>
#include <vector>

#include "data/Rows.hpp"
#include "entities/Entity.hpp"
#include "world/Tilemap.hpp"

namespace ss {

// One room: its tile grid and everything placed in it. The room owns its
// entities; the hero is not one of them because the hero moves between rooms.
class Room {
public:
    Room(const RoomData& data, Tilemap tiles) : data_(&data), tiles_(std::move(tiles)) {}

    EntityId spawn(std::unique_ptr<Entity> entity);
    Entity* find(EntityId id) const;
    void removeDead();

    const RoomRow& row() const { return data_->row; }
    const RoomData& data() const { return *data_; }
    Tilemap& tiles() { return tiles_; }
    const Tilemap& tiles() const { return tiles_; }
    std::vector<std::unique_ptr<Entity>>& entities() { return entities_; }
    const std::vector<std::unique_ptr<Entity>>& entities() const { return entities_; }
    Rect pixelBounds() const { return {0.0f, 0.0f, tiles_.pixelWidth(), tiles_.pixelHeight()}; }

private:
    const RoomData* data_;
    Tilemap tiles_;
    std::vector<std::unique_ptr<Entity>> entities_;
    std::uint32_t nextId_ = 2;  // 1 is reserved for the hero
};

}  // namespace ss
