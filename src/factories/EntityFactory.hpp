#pragma once

#include <array>
#include <functional>
#include <memory>

#include "data/Rows.hpp"
#include "entities/Entity.hpp"

namespace ss {

class ContentDb;
class AttackLibrary;
class SpriteLibrary;

// The single place where a spawn row becomes an object. Each spawn kind
// has a registered creator, so adding a kind is one registration instead
// of another branch in a switch spread over the code.
class EntityFactory {
public:
    using Creator = std::function<std::unique_ptr<Entity>(const SpawnRow&)>;

    EntityFactory(const ContentDb& db, const AttackLibrary& attacks, const SpriteLibrary* sprites);

    void registerKind(SpawnKind kind, Creator creator) { creators_[static_cast<std::size_t>(kind)] = std::move(creator); }
    std::unique_ptr<Entity> create(const SpawnRow& row) const;

private:
    std::array<Creator, 6> creators_{};
};

}  // namespace ss
