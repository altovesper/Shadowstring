#include "world/Tilemap.hpp"

#include <cmath>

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
    : width_(width), height_(height), solid_(std::move(solid)) {}

Tilemap Tilemap::fromRows(const std::vector<std::string>& rows) {
    int h = static_cast<int>(rows.size());
    int w = h > 0 ? static_cast<int>(rows[0].size()) : 0;
    std::vector<std::uint8_t> solid(static_cast<std::size_t>(w * h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) solid[static_cast<std::size_t>(y * w + x)] = rows[y][x] == '#' ? 1 : 0;
    return Tilemap(w, h, std::move(solid));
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
    solid_[static_cast<std::size_t>(ty * width_ + tx)] = value ? 1 : 0;
}

int Tilemap::depthBelowSurface(int tx, int ty) const {
    int d = 0;
    while (ty - d - 1 >= 0 && solid(tx, ty - d - 1)) ++d;
    return d;
}

void Tilemap::buildVisuals(std::uint32_t seed) {
    auto n = static_cast<std::size_t>(width_ * height_);
    visual_.assign(n, -1);
    cap_.assign(n, -1);
    decor_.clear();
    flip_.assign(n, 0);
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            auto i = static_cast<std::size_t>(y * width_ + x);
            if (solid_[i]) {
                int d = depthBelowSurface(x, y);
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
            // Air next to ground: rounded edge pieces from the sheet's side columns.
            bool rightSolid = x + 1 < width_ && solid(x + 1, y);
            bool leftSolid = x - 1 >= 0 && solid(x - 1, y);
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
            bool surface = solid(x, y) && !solid(x, y - 1) && solid(x + 1, y) && !solid(x + 1, y - 1);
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
            if (!solid(x, y) || solid(x, y - 1)) continue;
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

void Tilemap::draw(const Texture2D& sheet, Vec2 origin, int viewW, int viewH) const {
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
            if (visual_[i] >= 0) {
                Rectangle r = src(visual_[i]);
                if (flip_[i]) r.width = -r.width;
                DrawTextureRec(sheet, r, at, WHITE);
                // Fill the strip the lift leaves open under overhangs.
                if (!solid(x, y + 1) && y + 1 < height_) {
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
