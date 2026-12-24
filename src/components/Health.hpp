#pragma once

#include <algorithm>

namespace ss {

struct Health {
    int current = 1;
    int max = 1;

    bool dead() const { return current <= 0; }
    void damage(int amount) { current = std::max(0, current - amount); }
    void heal(int amount) { current = std::min(max, current + amount); }
};

}  // namespace ss
