#include "world/Room.hpp"

#include <algorithm>

namespace ss {

EntityId Room::spawn(std::unique_ptr<Entity> entity) {
    EntityId id{nextId_++};
    entity->setId(id);
    entities_.push_back(std::move(entity));
    return id;
}

Entity* Room::find(EntityId id) const {
    for (const auto& e : entities_)
        if (e->id() == id && e->alive()) return e.get();
    return nullptr;
}

void Room::removeDead() {
    std::erase_if(entities_, [](const std::unique_ptr<Entity>& e) { return !e->alive(); });
}

}  // namespace ss
