#pragma once

#include <memory>
#include <vector>

#include "abilities/Ability.hpp"

namespace ss {

class AbilitySet {
public:
    void grant(std::unique_ptr<Ability> ability) {
        if (!has(ability->id())) owned_.push_back(std::move(ability));
    }
    bool has(AbilityId id) const { return find(id) != nullptr; }

    Ability* find(AbilityId id) const {
        for (const auto& a : owned_)
            if (a->id() == id) return a.get();
        return nullptr;
    }
    template <typename T>
    T* get(AbilityId id) const {
        return static_cast<T*>(find(id));
    }

    void tick(Player& p) {
        for (auto& a : owned_) a->tick(p);
    }
    void onLand(Player& p) {
        for (auto& a : owned_) a->onLand(p);
    }

private:
    std::vector<std::unique_ptr<Ability>> owned_;
};

}  // namespace ss
