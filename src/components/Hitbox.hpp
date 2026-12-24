#pragma once

#include <array>

#include "combat/FrameData.hpp"
#include "components/HitRegistry.hpp"
#include "core/EntityId.hpp"

namespace ss {

// The striking box of one attack, lit only during the windows in its frame
// data. Separate from the sprite and from the physics body.
class Hitbox {
public:
    explicit Hitbox(Team team = Team::Player) : team_(team) {}

    void start(const FrameData* frames) {
        frames_ = frames;
        tick_ = 0;
        registry_.clear();
    }
    void stop() {
        frames_ = nullptr;
        tick_ = -1;
    }
    void advance() {
        if (frames_ != nullptr) ++tick_;
    }

    bool running() const { return frames_ != nullptr; }
    int tick() const { return tick_; }
    const FrameData* frames() const { return frames_; }
    Team team() const { return team_; }
    HitRegistry& registry() { return registry_; }

    // World rectangles lit on the current tick; returns how many were written.
    template <std::size_t N>
    std::size_t activeRects(Vec2 feet, Facing facing, std::array<Rect, N>& out) const {
        if (frames_ == nullptr) return 0;
        std::size_t n = 0;
        for (const HitboxWindow& w : frames_->boxes) {
            if (tick_ < w.fromTick || tick_ >= w.toTick || n >= N) continue;
            out[n++] = orient(w.local, facing).translated(feet);
        }
        return n;
    }

private:
    Team team_;
    const FrameData* frames_ = nullptr;
    int tick_ = -1;
    HitRegistry registry_;
};

}  // namespace ss
