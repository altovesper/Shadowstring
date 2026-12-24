#pragma once

#include <array>
#include <cstddef>

#include "core/Math.hpp"

namespace ss {

// The crimson threads a boss hangs from, one per phase (docs/FONDASI.md
// pillar 1). Each thread is a verlet rope pinned to an anchor above the
// screen and to a point on the boss, so it sways and lags behind the boss
// instead of following it rigidly. Cutting a thread splits it: the upper
// piece recoils up and out of view, the lower piece drops and fades.
class ShadowStrings {
public:
    static constexpr std::size_t kMaxStrings = 3;
    static constexpr std::size_t kNodes = 18;

    // Lays `count` taut threads from above the room top down to the hooks.
    void reset(std::size_t count, const std::array<Vec2, kMaxStrings>& hooks, float anchorY);
    // Hooks are the points on the boss; `slack` 0 keeps the threads taut.
    void tick(float dt, const std::array<Vec2, kMaxStrings>& hooks, float time);
    // Cuts the thread at `index` a little above its hook; returns where.
    Vec2 cut(std::size_t index);
    // How far each thread has dropped into view (0 to 1), for the entrance.
    void setReveal(float reveal) { reveal_ = reveal; }
    void setOpacity(float opacity) { opacity_ = opacity; }

    std::size_t intact() const;
    std::size_t count() const { return count_; }
    bool isCut(std::size_t index) const { return ropes_[index].cut; }
    // Position of node `n` of thread `i`, for tests.
    Vec2 node(std::size_t i, std::size_t n) const { return ropes_[i].nodes[n].p; }

    void draw(Vec2 origin) const;

private:
    struct Node {
        Vec2 p{};
        Vec2 prev{};
    };
    struct Piece {
        std::array<Node, kNodes> nodes{};
        std::size_t n = 0;
        float segment = 8.0f;
        bool pinTop = false;
        bool pinBottom = false;
        float alpha = 1.0f;
        int age = 0;   // ticks since the cut, -1 while whole
    };
    struct Rope {
        std::array<Node, kNodes> nodes{};
        float segment = 8.0f;
        float anchorX = 0.0f;   // trails the hook with a spring, so threads lean when the boss moves
        float anchorVx = 0.0f;
        float swayPhase = 0.0f;
        bool cut = false;
        Piece upper;            // after the cut
        Piece lower;
    };

    static void integrate(std::array<Node, kNodes>& nodes, std::size_t n, float dt, Vec2 force, float damping);
    static void constrain(std::array<Node, kNodes>& nodes, std::size_t n, float segment, bool pinTop, Vec2 top,
                          bool pinBottom, Vec2 bottom);
    static void drawChain(const std::array<Node, kNodes>& nodes, std::size_t n, Vec2 origin, float alpha, float reveal,
                          float topY, int emberEnd);

    std::array<Rope, kMaxStrings> ropes_{};
    std::size_t count_ = 0;
    float anchorY_ = -24.0f;
    float reveal_ = 1.0f;
    float opacity_ = 1.0f;
};

}  // namespace ss
