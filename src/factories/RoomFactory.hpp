#pragma once

#include <memory>
#include <string>

#include "world/Room.hpp"

namespace ss {

class ContentDb;
class EntityFactory;

// Builds a live Room from its rows: collision grid, autotiled look and one
// entity per spawn row (through EntityFactory).
class RoomFactory {
public:
    RoomFactory(const ContentDb& db, const EntityFactory& entities) : db_(db), entities_(entities) {}
    std::unique_ptr<Room> build(const std::string& roomId) const;

private:
    const ContentDb& db_;
    const EntityFactory& entities_;
};

}  // namespace ss
