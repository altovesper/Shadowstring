#include "world/Traversal.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <queue>

#include "components/PhysicsBody.hpp"
#include "core/Tuning.hpp"
#include "world/Tilemap.hpp"

namespace ss {
namespace {

constexpr float kDt = tuning::kDt;
constexpr int kMaxTicks = 260;

}  // namespace

JumpModel JumpModel::exact() {
    namespace mv = tuning::move;
    JumpModel m;
    m.runSpeed = mv::kRunSpeed;
    m.groundAccel = mv::kGroundAccel;
    m.groundDecel = mv::kGroundDecel;
    m.airControl = mv::kAirControl;
    m.jumpVelocity = mv::kJumpVelocity;
    m.gravityUp = mv::kGravityUp;
    m.gravityDown = mv::kGravityDown;
    m.apexSpeed = mv::kApexSpeed;
    m.apexScale = mv::kApexGravityScale;
    m.maxFall = mv::kMaxFall;
    m.dashSpeed = mv::kDashSpeed;
    m.dashTicks = mv::kDashTicks;
    m.cornerPx = mv::kCornerCorrectionPx;
    return m;
}

JumpModel JumpModel::comfortable() {
    // About 41 px of rise instead of 51 and 90 % of the run speed: a jump the
    // comfortable model makes has room to spare for a late press or a
    // short hold. No corner correction either: it is a rescue, not a plan.
    JumpModel m = exact();
    m.jumpVelocity *= 0.89f;
    m.runSpeed *= 0.9f;
    m.dashSpeed *= 0.9f;
    m.cornerPx = 0;
    return m;
}

TraversalMap::TraversalMap(const Tilemap& tiles, const JumpModel& model, bool dash)
    : width_(tiles.width()), height_(tiles.height()) {
    index_.assign(static_cast<std::size_t>(width_ * height_), -1);
    // A standing spot: solid underfoot, three free and thorn-free cells
    // above (the body is 44 px, under three tiles).
    for (int row = 0; row < height_; ++row) {
        for (int col = 0; col < width_; ++col) {
            if (!tiles.solid(col, row)) continue;
            bool clear = true;
            for (int k = 1; k <= 3 && clear; ++k) clear = !tiles.solid(col, row - k) && !tiles.thorn(col, row - k);
            if (!clear) continue;
            index_[static_cast<std::size_t>(row * width_ + col)] = static_cast<int>(nodes_.size());
            nodes_.push_back({col, row});
        }
    }
    out_.assign(nodes_.size(), {});
    auto add = [&](TraversalMove m) {
        out_[static_cast<std::size_t>(m.from)].push_back(static_cast<int>(moves_.size()));
        moves_.push_back(m);
    };
    for (int i = 0; i < static_cast<int>(nodes_.size()); ++i) {
        const Node& n = nodes_[static_cast<std::size_t>(i)];
        for (int dir : {-1, 1}) {
            int j = nodeAt(n.col + dir, n.row);
            if (j >= 0) add({TraversalMove::Kind::Walk, i, j, n.feet().x, dir, 0, -1, -1});
        }
        // Walking out of the room through an open side.
        bool openLeft = n.col == 0, openRight = n.col == width_ - 1;
        for (int k = 1; k <= 3; ++k) {
            openLeft = openLeft && !tiles.solid(-1, n.row - k);
            openRight = openRight && !tiles.solid(width_, n.row - k);
        }
        if (openLeft) add({TraversalMove::Kind::Exit, i, -1, n.feet().x, -1, 0, -1, -1});
        if (openRight) add({TraversalMove::Kind::Exit, i, -2, n.feet().x, 1, 0, -1, -1});
    }
    for (int i = 0; i < static_cast<int>(nodes_.size()); ++i) addSimMoves(i, model, dash, tiles);
}

int TraversalMap::nodeAt(int col, int row) const {
    if (col < 0 || col >= width_ || row < 0 || row >= height_) return -1;
    return index_[static_cast<std::size_t>(row * width_ + col)];
}

int TraversalMap::nodeAt(Vec2 feet) const {
    int row = static_cast<int>(std::lround(feet.y / 16.0f));
    if (std::fabs(feet.y - static_cast<float>(row * 16)) > 1.5f) return -1;
    int col = static_cast<int>(std::floor(feet.x / 16.0f));
    if (int n = nodeAt(col, row); n >= 0) return n;
    // Standing on a corner: the body still rests on the tile beside.
    float inTile = feet.x - static_cast<float>(col * 16);
    int other = inTile < 8.0f ? col - 1 : col + 1;
    return nodeAt(other, row);
}

void TraversalMap::addSimMoves(int index, const JumpModel& model, bool dash, const Tilemap& tiles) {
    const Node& n = nodes_[static_cast<std::size_t>(index)];
    float x = n.feet().x;
    // A straight jump, then jumps with the push started late and/or let go
    // early: together they cover a hop onto a shelf overhead, a long leap
    // and a short arc that drops onto a step.
    simulate(index, x, 0.0f, true, 0, 0, -1, -1, model, tiles);
    constexpr int kDelays[] = {0, 4, 8, 14, 20, 28, 36};
    constexpr int kReleases[] = {-1, 8, 16, 26};
    for (int dir : {-1, 1}) {
        bool runway = nodeAt(n.col - dir, n.row) >= 0;
        for (int delay : kDelays) {
            for (int release : kReleases) {
                float vx0 = delay == 0 && runway ? static_cast<float>(dir) * model.runSpeed : 0.0f;
                simulate(index, x, vx0, true, dir, delay, release, -1, model, tiles);
            }
        }
        // Stepping off an edge, with or without a run-up.
        if (nodeAt(n.col + dir, n.row) < 0) {
            for (int release : {-1, 4, 8, 14}) {
                simulate(index, x, 0.0f, false, dir, 0, release, -1, model, tiles);
                if (runway) simulate(index, x, static_cast<float>(dir) * model.runSpeed, false, dir, 0, release, -1, model, tiles);
            }
        }
        if (dash) {
            for (int at : {4, 12, 22, 32}) simulate(index, x, runway ? static_cast<float>(dir) * model.runSpeed : 0.0f, true, dir, 0, -1, at, model, tiles);
            simulate(index, x, runway ? static_cast<float>(dir) * model.runSpeed : 0.0f, false, dir, 0, -1, 0, model, tiles);
        }
    }
}

void TraversalMap::simulate(int from, float startX, float vx0, bool jump, int dir, int delay, int release, int dashAt,
                            const JumpModel& model, const Tilemap& tiles) {
    const Node& n = nodes_[static_cast<std::size_t>(from)];
    Vec2 feet{startX, static_cast<float>(n.row * 16)};
    Vec2 v{vx0, jump ? -model.jumpVelocity : 0.0f};
    bool airborne = jump;
    int dashLeft = 0;
    bool dashed = false;
    float w = static_cast<float>(width_ * 16);
    for (int t = 0; t < kMaxTicks; ++t) {
        bool pushing = t >= delay && (release < 0 || t < delay + release);
        float moveX = pushing ? static_cast<float>(dir) : 0.0f;
        if (dashAt >= 0 && t == dashAt && !dashed) {
            dashed = true;
            dashLeft = model.dashTicks;
        }
        if (dashLeft > 0) {
            v = {static_cast<float>(dir) * model.dashSpeed, 0.0f};
            if (--dashLeft == 0) v.x = static_cast<float>(dir) * model.runSpeed;
        } else {
            float scale = airborne ? model.airControl : 1.0f;
            float target = moveX * model.runSpeed;
            if (std::fabs(moveX) > 0.1f) {
                bool reversing = v.x * target < 0.0f;
                float accel = model.groundAccel + (reversing ? model.groundDecel : 0.0f);
                v.x = approach(v.x, target, accel * scale * kDt);
            } else {
                v.x = approach(v.x, 0.0f, model.groundDecel * scale * kDt);
            }
            if (airborne) {
                float g = v.y < 0.0f ? model.gravityUp : model.gravityDown;
                if (jump && std::fabs(v.y) < model.apexSpeed) g *= model.apexScale;
                v.y = std::min(v.y + g * kDt, model.maxFall);
            }
        }
        Rect box = model.body.translated(feet);
        SweepResult r = sweepAABB(tiles, box, v * kDt, model.cornerPx);
        feet.x += r.box.x - box.x;
        feet.y += r.box.y - box.y;
        if (r.hitX) v.x = 0.0f;
        if (r.hitY) v.y = 0.0f;
        Rect now = model.body.translated(feet);
        if (tiles.touchesThorns(now)) return;
        if (feet.x < 4.0f || feet.x > w - 4.0f) {
            // A door only takes the hero when the feet are in its opening
            // (WorldSim::checkLinks): the row just above the feet must be
            // open at the edge, with the door's floor at most four rows down.
            int edge = feet.x < 4.0f ? 0 : width_ - 1;
            int row = static_cast<int>(std::floor((feet.y - 1.0f) / 16.0f));
            int floorRow = row;
            while (floorRow < height_ && !tiles.solid(edge, floorRow)) ++floorRow;
            if (row < 0 || tiles.solid(edge, row) || floorRow - row > 4) return;
            out_[static_cast<std::size_t>(from)].push_back(static_cast<int>(moves_.size()));
            moves_.push_back({TraversalMove::Kind::Exit, from, feet.x < 4.0f ? -1 : -2, startX, dir, delay, release, dashAt, jump});
            return;
        }
        bool grounded = v.y >= 0.0f && !tiles.regionFree(now.translated({0.0f, 0.5f}));
        if (!airborne) {
            if (!grounded) airborne = true;
            else if (t > 40) return;  // walked into a wall, never left the ground
            continue;
        }
        if (grounded && t > 0) {
            int to = nodeAt(feet);
            if (to < 0 || to == from) return;
            for (int m : out_[static_cast<std::size_t>(from)])
                if (moves_[static_cast<std::size_t>(m)].to == to) return;  // a simpler way is already known
            out_[static_cast<std::size_t>(from)].push_back(static_cast<int>(moves_.size()));
            moves_.push_back({jump ? TraversalMove::Kind::Jump : TraversalMove::Kind::Drop, from, to, startX, dir, delay, release, dashAt, jump});
            return;
        }
        if (feet.y > static_cast<float>(height_ * 16 + 64)) return;
    }
}

std::vector<bool> TraversalMap::reachable(int start) const { return reachable(std::vector<int>{start}); }

std::vector<bool> TraversalMap::reachable(const std::vector<int>& starts) const {
    std::vector<bool> seen(nodes_.size(), false);
    std::deque<int> open;
    for (int s : starts)
        if (s >= 0 && !seen[static_cast<std::size_t>(s)]) {
            seen[static_cast<std::size_t>(s)] = true;
            open.push_back(s);
        }
    while (!open.empty()) {
        int at = open.front();
        open.pop_front();
        for (int m : out_[static_cast<std::size_t>(at)]) {
            int to = moves_[static_cast<std::size_t>(m)].to;
            if (to < 0 || seen[static_cast<std::size_t>(to)]) continue;
            seen[static_cast<std::size_t>(to)] = true;
            open.push_back(to);
        }
    }
    return seen;
}

bool TraversalMap::leaves(int node, bool rightEdge) const {
    if (node < 0) return false;
    for (int m : out_[static_cast<std::size_t>(node)]) {
        const TraversalMove& mv = moves_[static_cast<std::size_t>(m)];
        if (mv.kind == TraversalMove::Kind::Exit && mv.to == (rightEdge ? -2 : -1)) return true;
    }
    return false;
}

std::vector<TraversalMove> TraversalMap::path(int from, int to) const {
    // Dijkstra: walking a tile costs 1, any jump or drop costs 6, so the
    // route prefers ground and takes as few leaps as it can. `to` < 0 asks
    // for a way out of the room on that side.
    std::vector<int> dist(nodes_.size(), std::numeric_limits<int>::max());
    std::vector<int> via(nodes_.size(), -1);
    using Item = std::pair<int, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
    if (from < 0) return {};
    dist[static_cast<std::size_t>(from)] = 0;
    open.push({0, from});
    int bestExit = -1, bestExitCost = std::numeric_limits<int>::max();
    while (!open.empty()) {
        auto [d, at] = open.top();
        open.pop();
        if (d > dist[static_cast<std::size_t>(at)]) continue;
        if (at == to) break;
        for (int m : out_[static_cast<std::size_t>(at)]) {
            const TraversalMove& mv = moves_[static_cast<std::size_t>(m)];
            bool stroll = mv.kind == TraversalMove::Kind::Walk ||
                          (mv.kind == TraversalMove::Kind::Exit && !mv.jump && mv.dashAt < 0);
            int cost = stroll ? 1 : 6;
            if (mv.to < 0) {
                if (mv.to == to && d + cost < bestExitCost) {
                    bestExitCost = d + cost;
                    bestExit = m;
                }
                continue;
            }
            auto ti = static_cast<std::size_t>(mv.to);
            if (d + cost < dist[ti]) {
                dist[ti] = d + cost;
                via[ti] = m;
                open.push({d + cost, mv.to});
            }
        }
    }
    std::vector<TraversalMove> route;
    int cur = -1;
    if (to < 0) {
        if (bestExit < 0) return {};
        route.push_back(moves_[static_cast<std::size_t>(bestExit)]);
        cur = moves_[static_cast<std::size_t>(bestExit)].from;
    } else {
        if (dist[static_cast<std::size_t>(to)] == std::numeric_limits<int>::max()) return {};
        cur = to;
    }
    while (cur != from) {
        int m = via[static_cast<std::size_t>(cur)];
        route.push_back(moves_[static_cast<std::size_t>(m)]);
        cur = moves_[static_cast<std::size_t>(m)].from;
    }
    std::reverse(route.begin(), route.end());
    return route;
}

}  // namespace ss
