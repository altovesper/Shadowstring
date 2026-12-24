#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"

namespace ss {

class Tilemap;

// The hero's movement as plain numbers, so a room can be searched for every
// spot the hero can stand on and every jump between them without running
// the game. `exact()` is docs/FONDASI.md section 7; `comfortable()` keeps a
// margin (about 80 % of the jump height, 90 % of the speed), so a room that
// passes with it never asks for a pixel-perfect jump.
struct JumpModel {
    float runSpeed = 0.0f;
    float groundAccel = 0.0f;
    float groundDecel = 0.0f;
    float airControl = 0.0f;
    float jumpVelocity = 0.0f;
    float gravityUp = 0.0f;
    float gravityDown = 0.0f;
    float apexSpeed = 0.0f;
    float apexScale = 0.0f;
    float maxFall = 0.0f;
    float dashSpeed = 0.0f;
    int dashTicks = 0;
    int cornerPx = 0;
    Rect body{-7.0f, -44.0f, 14.0f, 44.0f};

    static JumpModel exact();
    static JumpModel comfortable();
};

// One way from a standing spot to another, as the inputs a player gives:
// walk to `startX`, then jump (or step off), push `dir` after `delay` ticks
// and let go after `release` ticks (-1: hold), dash at tick `dashAt`.
struct TraversalMove {
    enum class Kind : std::uint8_t { Walk, Jump, Drop, Exit };
    Kind kind = Kind::Walk;
    int from = -1;
    int to = -1;      // node index; for Exit, -1 (left) or -2 (right)
    float startX = 0.0f;
    int dir = 0;
    int delay = 0;
    int release = -1;
    int dashAt = -1;
    bool jump = false;  // an Exit that starts with a jump or a step off a ledge
};

// Every standing spot of a room (a solid tile with room for the hero's
// body above it, no thorns) and the moves that join them, found by running
// the jump model through the real collision sweep.
class TraversalMap {
public:
    struct Node {
        int col = 0;
        int row = 0;  // the solid tile the feet rest on
        Vec2 feet() const { return {static_cast<float>(col * 16 + 8), static_cast<float>(row * 16)}; }
    };

    TraversalMap(const Tilemap& tiles, const JumpModel& model, bool dash = false);

    const std::vector<Node>& nodes() const { return nodes_; }
    const std::vector<TraversalMove>& moves() const { return moves_; }
    // The node under a pair of feet (or the nearest one on the same row
    // within half a tile), -1 when the feet are not on a standing spot.
    int nodeAt(Vec2 feet) const;
    int nodeAt(int col, int row) const;
    // Nodes reachable from `start` (true per node).
    std::vector<bool> reachable(int start) const;
    std::vector<bool> reachable(const std::vector<int>& starts) const;
    // Shortest list of moves from `from` to `to` (fewest moves, walks cheap).
    std::vector<TraversalMove> path(int from, int to) const;
    // A move that walks off the room's side at a floor row, if any node
    // reaches it; used for room links.
    bool leaves(int node, bool rightEdge) const;

private:
    void addSimMoves(int index, const JumpModel& model, bool dash, const Tilemap& tiles);
    void simulate(int from, float startX, float vx0, bool jump, int dir, int delay, int release, int dashAt,
                  const JumpModel& model, const Tilemap& tiles);

    int width_ = 0;
    int height_ = 0;
    std::vector<Node> nodes_;
    std::vector<int> index_;  // per cell: node or -1
    std::vector<TraversalMove> moves_;
    std::vector<std::vector<int>> out_;  // move indices per node
};

}  // namespace ss
