#include "components/PhysicsBody.hpp"

#include <cmath>

#include "world/Tilemap.hpp"

namespace ss {
namespace {

constexpr float kEps = 1e-3f;
constexpr float T = static_cast<float>(Tilemap::kTile);

int cell(float v) { return static_cast<int>(std::floor(v / T)); }

bool columnBlocked(const Tilemap& tiles, int col, const Rect& box) {
    for (int row = cell(box.top()); row <= cell(box.bottom() - kEps); ++row)
        if (tiles.solid(col, row)) return true;
    return false;
}

bool rowBlocked(const Tilemap& tiles, int row, const Rect& box) {
    for (int col = cell(box.left()); col <= cell(box.right() - kEps); ++col)
        if (tiles.solid(col, row)) return true;
    return false;
}

// Returns the travelled distance along Y and whether a tile stopped it.
float sweepY(const Tilemap& tiles, const Rect& box, float dy, bool& hit) {
    hit = false;
    if (dy > 0.0f) {
        float lead = box.bottom();
        for (int row = cell(lead); row <= cell(lead + dy - kEps); ++row) {
            if (rowBlocked(tiles, row, box)) {
                hit = true;
                return std::max(0.0f, static_cast<float>(row) * T - lead);
            }
        }
    } else if (dy < 0.0f) {
        float lead = box.top();
        for (int row = cell(lead - kEps); row >= cell(lead + dy); --row) {
            if (rowBlocked(tiles, row, box)) {
                hit = true;
                return std::min(0.0f, static_cast<float>(row + 1) * T - lead);
            }
        }
    }
    return dy;
}

}  // namespace

SweepResult sweepAABB(const Tilemap& tiles, Rect box, Vec2 delta, int cornerPx) {
    SweepResult r;

    if (delta.x > 0.0f) {
        float lead = box.right();
        float moved = delta.x;
        for (int col = cell(lead); col <= cell(lead + delta.x - kEps); ++col) {
            if (columnBlocked(tiles, col, box)) {
                moved = std::max(0.0f, static_cast<float>(col) * T - lead);
                r.hitX = true;
                break;
            }
        }
        box.x += moved;
    } else if (delta.x < 0.0f) {
        float lead = box.left();
        float moved = delta.x;
        for (int col = cell(lead - kEps); col >= cell(lead + delta.x); --col) {
            if (columnBlocked(tiles, col, box)) {
                moved = std::min(0.0f, static_cast<float>(col + 1) * T - lead);
                r.hitX = true;
                break;
            }
        }
        box.x += moved;
    }

    bool hit = false;
    float movedY = sweepY(tiles, box, delta.y, hit);
    if (hit && delta.y < 0.0f && cornerPx > 0) {
        // Corner correction: try small sideways nudges, nearest first.
        auto tryNudge = [&](float dx) {
            Rect nudged = box.translated({dx, 0.0f});
            if (!tiles.regionFree(nudged)) return false;
            bool nudgedHit = false;
            float m = sweepY(tiles, nudged, delta.y, nudgedHit);
            if (nudgedHit) return false;
            box = nudged;
            movedY = m;
            r.corrected = dx;
            return true;
        };
        for (int n = 1; n <= cornerPx && hit; ++n)
            if (tryNudge(-static_cast<float>(n)) || tryNudge(static_cast<float>(n))) hit = false;
    }
    box.y += movedY;
    if (hit) {
        r.hitY = true;
        r.landed = delta.y > 0.0f;
        r.bumpedHead = delta.y < 0.0f;
    }
    r.box = box;
    return r;
}

SweepResult PhysicsBody::integrate(Vec2& feet, const Tilemap& tiles, float dt) {
    Rect before = worldBox(feet);
    SweepResult r = sweepAABB(tiles, before, velocity * dt, cornerCorrectionPx);
    feet.x += r.box.x - before.x;
    feet.y += r.box.y - before.y;
    if (r.hitX) velocity.x = 0.0f;
    if (r.hitY) velocity.y = 0.0f;
    // Grounded means a solid tile sits right under the feet.
    Rect probe = r.box.translated({0.0f, 0.5f});
    grounded = velocity.y >= 0.0f && !tiles.regionFree(probe);
    return r;
}

}  // namespace ss
