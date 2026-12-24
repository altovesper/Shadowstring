#pragma once

#include <array>

#include "core/EntityId.hpp"

namespace ss {

// Targets already struck by the current swing. Cleared when a new attack
// starts, so one swing lands at most once per target.
class HitRegistry {
public:
    static constexpr std::size_t kCapacity = 16;

    bool contains(EntityId id) const {
        for (std::size_t i = 0; i < count_; ++i)
            if (ids_[i] == id) return true;
        return false;
    }
    // Returns false if the target was already hit by this swing.
    bool record(EntityId id) {
        if (contains(id)) return false;
        if (count_ < kCapacity) ids_[count_++] = id;
        return true;
    }
    void clear() { count_ = 0; }
    std::size_t size() const { return count_; }

private:
    std::array<EntityId, kCapacity> ids_{};
    std::size_t count_ = 0;
};

}  // namespace ss
