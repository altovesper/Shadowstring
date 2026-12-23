#pragma once

#include <algorithm>

namespace ss {

// Freezes the world simulation for a few ticks after a hit. Overlapping
// requests take the largest value; they never add up.
class HitStop {
public:
    void request(int ticks) { remaining_ = std::max(remaining_, ticks); }
    bool active() const { return remaining_ > 0; }
    void tick() {
        if (remaining_ > 0) --remaining_;
    }
    int remaining() const { return remaining_; }
    void clear() { remaining_ = 0; }

private:
    int remaining_ = 0;
};

}  // namespace ss
