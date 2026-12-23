#include "world/Tilemap.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/Random.hpp"
#include "raylib.h"

namespace ss {
namespace {

// Gothicvania Swamp tileset layout (21 columns of 16 px).
constexpr int kSheetColumns = 21;
constexpr int kSurfaceStrips[2] = {2, 14};    // five-wide strips, top row
constexpr int kRowStep = kSheetColumns;        // next depth row is one sheet row down
constexpr int kLeftCap = 0;                    // column 0, rows 0..3
constexpr int kRightCap = 20;                  // column 20, rows 0..3
constexpr int kDeepFill[2] = {65, 77};
// The grass surface starts about 5 px into the top tiles; lift the art so
// feet rest on the drawn ground, not 5 px above it.
constexpr int kArtLift = 5;

}  // namespace

Tilemap::Tilemap(int width, int height, std::vector<std::uint8_t> solid)
    : width_(width), height_(height), solid_(std::move(solid)) {
    cells_.resize(solid_.size());
    for (std::size_t i = 0; i < solid_.size(); ++i) cells_[i] = static_cast<std::uint8_t>(solid_[i] ? Cell::Solid : Cell::Air);
}

Tilemap Tilemap::fromRows(const std::vector<std::string>& rows) {
    int h = static_cast<int>(rows.size());
    int w = h > 0 ? static_cast<int>(rows[0].size()) : 0;
    std::vector<std::uint8_t> solid(static_cast<std::size_t>(w * h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) solid[static_cast<std::size_t>(y * w + x)] = rows[y][x] == '#' ? 1 : 0;
    Tilemap map(w, h, std::move(solid));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            auto i = static_cast<std::size_t>(y * w + x);
            if (rows[y][x] == '^') map.cells_[i] = static_cast<std::uint8_t>(Cell::Thorn);
            if (rows[y][x] == 'F') {
                map.cells_[i] = static_cast<std::uint8_t>(Cell::False);
                ++map.falseCount_;
            }
        }
    return map;
}

Tilemap::Cell Tilemap::cell(int tx, int ty) const {
    if (tx < 0 || tx >= width_ || ty < 0 || ty >= height_) return solid(tx, ty) ? Cell::Solid : Cell::Air;
    return static_cast<Cell>(cells_[static_cast<std::size_t>(ty * width_ + tx)]);
}

bool Tilemap::looksSolid(int tx, int ty) const {
    if (tx < 0 || tx >= width_ || ty < 0 || ty >= height_) return solid(tx, ty);
    Cell c = cell(tx, ty);
    return c == Cell::Solid || c == Cell::False;
}

bool Tilemap::touchesThorns(const Rect& box) const {
    // Only the lower 10 px of a thorn cell is sharp, so brushing the tips
    // while jumping across does not count.
    constexpr float eps = 1e-3f;
    int x0 = static_cast<int>(std::floor(box.left() / kTile));
    int x1 = static_cast<int>(std::floor((box.right() - eps) / kTile));
    int y0 = static_cast<int>(std::floor(box.top() / kTile));
    int y1 = static_cast<int>(std::floor((box.bottom() - eps) / kTile));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (thorn(x, y) && box.bottom() > static_cast<float>(y * kTile) + 6.0f) return true;
    return false;
}

bool Tilemap::solid(int tx, int ty) const {
    if (tx < 0 || tx >= width_) {
        if (ty < 0 || ty >= height_) return ty >= 0;
        const auto& open = tx < 0 ? openLeft_ : openRight_;
        return open.empty() || open[static_cast<std::size_t>(ty)] == 0;
    }
    if (ty >= height_) return true;
    if (ty < 0) return false;
    return solid_[static_cast<std::size_t>(ty * width_ + tx)] != 0;
}

bool Tilemap::regionFree(const Rect& box) const {
    constexpr float eps = 1e-3f;
    int x0 = static_cast<int>(std::floor(box.left() / kTile));
    int x1 = static_cast<int>(std::floor((box.right() - eps) / kTile));
    int y0 = static_cast<int>(std::floor(box.top() / kTile));
    int y1 = static_cast<int>(std::floor((box.bottom() - eps) / kTile));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (solid(x, y)) return false;
    return true;
}

void Tilemap::setEdgeOpen(bool rightEdge, int rowFrom, int rowTo, bool open) {
    auto& rows = rightEdge ? openRight_ : openLeft_;
    if (rows.empty()) rows.assign(static_cast<std::size_t>(height_), 0);
    for (int y = std::max(0, rowFrom); y < std::min(height_, rowTo); ++y) rows[static_cast<std::size_t>(y)] = open ? 1 : 0;
}

void Tilemap::setSolid(int tx, int ty, bool value) {
    if (tx < 0 || tx >= width_ || ty < 0 || ty >= height_) return;
    auto i = static_cast<std::size_t>(ty * width_ + tx);
    solid_[i] = value ? 1 : 0;
    cells_[i] = static_cast<std::uint8_t>(value ? Cell::Solid : Cell::Air);
}

int Tilemap::depthBelowSurface(int tx, int ty) const {
    int d = 0;
    while (ty - d - 1 >= 0 && looksSolid(tx, ty - d - 1)) ++d;
    return d;
}

void Tilemap::buildVisuals(std::uint32_t seed) {
    auto n = static_cast<std::size_t>(width_ * height_);
    visual_.assign(n, -1);
    cap_.assign(n, -1);
    decor_.clear();
    flip_.assign(n, 0);
    // Depth into the ground per cell. A block resting on the ground (a log,
    // a mound) makes the columns under it deeper than the ground beside it;
    // when lower ground is found on both sides within a short reach, those
    // cells take the ground's band, so the block sits on the grass and
    // leaves no flat dark shaft below. Steps and cliffs reach a wall on one
    // side and keep their own depth.
    std::vector<int> orig(n, 0);
    for (int y = 0; y < height_; ++y)
        for (int x = 0; x < width_; ++x)
            if (looksSolid(x, y)) orig[static_cast<std::size_t>(y * width_ + x)] = depthBelowSurface(x, y);
    std::vector<int> depth = orig;
    constexpr int kReach = 12;
    auto eligible = [](int own, int other) { return own >= 3 ? other >= 1 && other < own : own >= 1 && other == 0; };
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            int own = orig[static_cast<std::size_t>(y * width_ + x)];
            if (own == 0 || !looksSolid(x, y)) continue;
            auto scan = [&](int dir) {
                for (int k = 1; k <= kReach; ++k) {
                    int nx = x + dir * k;
                    if (nx < 0 || nx >= width_ || !looksSolid(nx, y)) return -1;
                    int v = orig[static_cast<std::size_t>(y * width_ + nx)];
                    if (eligible(own, v)) return v;
                }
                return -1;
            };
            int l = scan(-1), r = scan(1);
            if (l >= 0 && r >= 0) depth[static_cast<std::size_t>(y * width_ + x)] = std::max(l, r);
        }
    }
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            auto i = static_cast<std::size_t>(y * width_ + x);
            if (looksSolid(x, y)) {
                int d = depth[i];
                // Break the five-tile rhythm of the sheet: every column picks
                // its own strip, its own tile in the strip and a mirror bit.
                // A column keeps its choice all the way down, so the layers
                // of earth still line up vertically.
                std::uint32_t h = hash2(x, 0, seed);
                int strip = (h & 3u) == 0 ? 1 : 0;
                int column = static_cast<int>((h >> 4) % 5u);
                flip_[i] = static_cast<std::uint8_t>((h >> 9) & 1u);
                if (d < 3) {
                    visual_[i] = static_cast<std::int16_t>(kSurfaceStrips[strip] + column + d * kRowStep);
                } else {
                    visual_[i] = static_cast<std::int16_t>(kDeepFill[strip] + column);
                }
                continue;
            }
            if (cell(x, y) == Cell::Thorn) continue;  // thorns are drawn by drawThorns
            // Air next to ground: rounded edge pieces from the sheet's side columns.
            bool rightSolid = x + 1 < width_ && looksSolid(x + 1, y);
            bool leftSolid = x - 1 >= 0 && looksSolid(x - 1, y);
            if (rightSolid) {
                int d = std::min(depthBelowSurface(x + 1, y), 3);
                cap_[i] = static_cast<std::int16_t>(kLeftCap + d * kRowStep);
            } else if (leftSolid) {
                int d = std::min(depthBelowSurface(x - 1, y), 3);
                cap_[i] = static_cast<std::int16_t>(kRightCap + d * kRowStep);
            }
        }
    }
    // Ferns on open ground, placed from a hash so every build looks the
    // same. They stay behind the hero and are fogged at draw time so they
    // read as undergrowth, never as dark shapes in front of the action.
    for (int y = 1; y < height_; ++y) {
        for (int x = 1; x + 2 < width_; ++x) {
            bool surface = solid(x, y) && cell(x, y - 1) == Cell::Air && solid(x + 1, y) && cell(x + 1, y - 1) == Cell::Air;
            if (!surface) continue;
            std::uint32_t h = hash2(x, y, seed ^ 0xC0FFEEu);
            float px = static_cast<float>(x * kTile);
            float py = static_cast<float>(y * kTile - kArtLift + 3);
            // The fern's stem ends 6 px above its tile bottom, so it is sunk to grow from the grass.
            if (h % 17u == 0) {
                decor_.push_back({86, 2, 3, px, py + 6.0f, false});
                x += 5;
            }
        }
    }
}

void Tilemap::drawGrass(Vec2 origin, int viewW, int viewH, Color dark, Color light) const {
    // A fringe of short blades along every top surface, so the ground edge
    // is soft and irregular rather than the sheet's straight seam.
    int x0 = std::max(0, static_cast<int>(std::floor(origin.x / kTile)) - 1);
    int y0 = std::max(1, static_cast<int>(std::floor(origin.y / kTile)) - 1);
    int x1 = std::min(width_ - 1, x0 + viewW / kTile + 3);
    int y1 = std::min(height_ - 1, y0 + viewH / kTile + 3);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!looksSolid(x, y) || looksSolid(x, y - 1) || thorn(x, y - 1)) continue;
            int top = y * kTile + 1 - static_cast<int>(origin.y);
            int left = x * kTile - static_cast<int>(origin.x);
            for (int b = 0; b < kTile; b += 2) {
                std::uint32_t h = hash2(x * kTile + b, y, 0xB1ADEu);
                int len = static_cast<int>(h % 5u);  // 0 to 4 px
                if (len == 0) continue;
                int bx = left + b + static_cast<int>((h >> 3) & 1u);
                DrawRectangle(bx, top - len, 1, len, (h & 64u) ? light : dark);
            }
        }
    }
}

void Tilemap::drawThorns(Vec2 origin, int viewW, int viewH, Color dark, Color mid, Color tip) const {
    // Bramble: a dark tangle along the cell's floor with tall hooked spikes,
    // their points in the danger red, so a pit of them reads at a glance.
    int x0 = std::max(0, static_cast<int>(std::floor(origin.x / kTile)) - 1);
    int y0 = std::max(0, static_cast<int>(std::floor(origin.y / kTile)) - 1);
    int x1 = std::min(width_ - 1, x0 + viewW / kTile + 3);
    int y1 = std::min(height_ - 1, y0 + viewH / kTile + 3);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!thorn(x, y)) continue;
            int left = x * kTile - static_cast<int>(origin.x);
            int bottom = (y + 1) * kTile - static_cast<int>(origin.y);
            DrawRectangle(left, bottom - 6, kTile, 6, dark);
            for (int s = 0; s < 3; ++s) {
                std::uint32_t h = hash2(x * 3 + s, y, 0x7402u);
                int sx = left + 2 + s * 5 + static_cast<int>(h % 2u);
                int len = 9 + static_cast<int>((h >> 3) % 6u);
                int lean = (h & 32u) ? 1 : -1;
                for (int k = 0; k < len; ++k) {
                    int px = sx + (k * lean) / 5;
                    int w = k < len / 3 ? 2 : 1;
                    Color c = k >= len - 2 ? tip : mid;
                    DrawRectangle(px, bottom - 4 - k, w, 1, c);
                }
                // A hooked side thorn halfway up.
                int hy = bottom - 4 - len / 2;
                int hx = sx + (len / 2 * lean) / 5;
                DrawRectangle(hx - lean * 2, hy, 2, 1, mid);
                DrawRectangle(hx - lean * 3, hy - 1, 1, 1, tip);
            }
        }
    }
}

void Tilemap::draw(const Texture2D& sheet, Vec2 origin, int viewW, int viewH, bool falseWalls) const {
    int x0 = std::max(0, static_cast<int>(std::floor(origin.x / kTile)) - 1);
    int y0 = std::max(0, static_cast<int>(std::floor(origin.y / kTile)) - 1);
    int x1 = std::min(width_ - 1, x0 + viewW / kTile + 3);
    int y1 = std::min(height_ - 1, y0 + viewH / kTile + 3);
    auto src = [](int index) {
        return Rectangle{static_cast<float>((index % kSheetColumns) * kTile),
                         static_cast<float>((index / kSheetColumns) * kTile), kTile, kTile};
    };
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            auto i = static_cast<std::size_t>(y * width_ + x);
            Vector2 at{static_cast<float>(x * kTile) - origin.x, static_cast<float>(y * kTile - kArtLift) - origin.y};
            if ((cells_[i] == static_cast<std::uint8_t>(Cell::False)) != falseWalls) continue;
            if (visual_[i] >= 0) {
                Rectangle r = src(visual_[i]);
                if (flip_[i]) r.width = -r.width;
                // A false wall thins out while the hero stands inside it.
                bool fake = cells_[i] == static_cast<std::uint8_t>(Cell::False);
                auto a = static_cast<unsigned char>(fake ? 255.0f * (1.0f - 0.7f * falseReveal_) : 255.0f);
                DrawTextureRec(sheet, r, at, Color{255, 255, 255, a});
                // Fill the strip the lift leaves open under overhangs.
                if (!looksSolid(x, y + 1) && y + 1 < height_) {
                    Rectangle s = src(kDeepFill[0] + (x % 5));
                    s.height = kArtLift;
                    DrawTextureRec(sheet, s, {at.x, at.y + kTile}, WHITE);
                }
            } else if (cap_[i] >= 0) {
                DrawTextureRec(sheet, src(cap_[i]), at, WHITE);
            }
        }
    }
}

void Tilemap::drawDecor(const Texture2D& sheet, Vec2 origin, bool front) const {
    for (const Decor& d : decor_) {
        if (d.front != front) continue;
        Rectangle s{static_cast<float>((d.tile % kSheetColumns) * kTile), static_cast<float>((d.tile / kSheetColumns) * kTile),
                    static_cast<float>(d.tilesW * kTile), static_cast<float>(d.tilesH * kTile)};
        Vector2 at{d.x - origin.x, d.y - static_cast<float>(d.tilesH * kTile) - origin.y};
        if (at.x < -64 || at.x > 560 || at.y < -64 || at.y > 340) continue;
        DrawTextureRec(sheet, s, at, WHITE);
    }
}

}  // namespace ss
