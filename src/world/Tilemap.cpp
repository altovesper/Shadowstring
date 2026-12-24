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
        for (int x = 0; x < w; ++x) {
            char c = rows[y][x];
            solid[static_cast<std::size_t>(y * w + x)] = c == '#' || c == 'S' || c == 'L' ? 1 : 0;
        }
    Tilemap map(w, h, std::move(solid));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            auto i = static_cast<std::size_t>(y * w + x);
            if (rows[y][x] == '^') map.cells_[i] = static_cast<std::uint8_t>(Cell::Thorn);
            if (rows[y][x] == 'S') map.cells_[i] = static_cast<std::uint8_t>(Cell::Stone);
            if (rows[y][x] == 'L') map.cells_[i] = static_cast<std::uint8_t>(Cell::Log);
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

bool Tilemap::ledgeCell(int tx, int ty) const {
    if (tx < 0 || tx >= width_ || ty < 0 || ty >= height_ || ledgeMask_.empty()) return false;
    return ledgeMask_[static_cast<std::size_t>(ty * width_ + tx)] != 0;
}

void Tilemap::findLedges() {
    // Flood each solid block; a block that never touches the grid's edge and
    // is at most two tiles thick in every column is a floating ledge.
    auto n = static_cast<std::size_t>(width_ * height_);
    ledgeMask_.assign(n, 0);
    ledges_.clear();
    std::vector<int> label(n, -1);
    std::vector<int> stack;
    int next = 0;
    for (int sy = 0; sy < height_; ++sy) {
        for (int sx = 0; sx < width_; ++sx) {
            auto si = static_cast<std::size_t>(sy * width_ + sx);
            if (cells_[si] != static_cast<std::uint8_t>(Cell::Solid) || label[si] >= 0) continue;
            std::vector<int> cells;
            bool edge = false;
            stack.assign(1, static_cast<int>(si));
            label[si] = next;
            while (!stack.empty()) {
                int i = stack.back();
                stack.pop_back();
                cells.push_back(i);
                int x = i % width_, y = i / width_;
                if (x == 0 || y == 0 || x == width_ - 1 || y == height_ - 1) edge = true;
                const int nx[4] = {x - 1, x + 1, x, x};
                const int ny[4] = {y, y, y - 1, y + 1};
                for (int k = 0; k < 4; ++k) {
                    if (nx[k] < 0 || ny[k] < 0 || nx[k] >= width_ || ny[k] >= height_) continue;
                    auto j = static_cast<std::size_t>(ny[k] * width_ + nx[k]);
                    if (label[j] >= 0 || cells_[j] != static_cast<std::uint8_t>(Cell::Solid)) continue;
                    label[j] = next;
                    stack.push_back(static_cast<int>(j));
                }
            }
            ++next;
            if (edge) continue;
            int minX = width_, maxX = -1, minY = height_, maxY = -1;
            for (int i : cells) {
                minX = std::min(minX, i % width_);
                maxX = std::max(maxX, i % width_);
                minY = std::min(minY, i / width_);
                maxY = std::max(maxY, i / width_);
            }
            // Only flat, thin, rectangular blocks: anything shaped stays earth.
            int rows = maxY - minY + 1;
            if (rows > 2 || static_cast<int>(cells.size()) != rows * (maxX - minX + 1)) continue;
            for (int i : cells) ledgeMask_[static_cast<std::size_t>(i)] = 1;
            ledges_.push_back({minX, maxX, minY, rows});
        }
    }
}

void Tilemap::buildVisuals(std::uint32_t seed) {
    findLedges();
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
    auto eligible = [](int own, int other) { return other < own; };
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
            // Buried under the bump, a cell never shows a grass edge again.
            if (l >= 0 && r >= 0) depth[static_cast<std::size_t>(y * width_ + x)] = std::max(1, std::max(l, r));
        }
    }
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            auto i = static_cast<std::size_t>(y * width_ + x);
            if (ledgeMask_[i]) continue;  // drawn by drawLedges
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
            if (cell(x, y) == Cell::Stone || cell(x, y) == Cell::Log) continue;  // drawStone, drawLogs
            // Air next to ground: rounded edge pieces from the sheet's side columns.
            bool rightSolid = x + 1 < width_ && looksSolid(x + 1, y) && !ledgeCell(x + 1, y);
            bool leftSolid = x - 1 >= 0 && looksSolid(x - 1, y) && !ledgeCell(x - 1, y);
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
            bool surface = cell(x, y) == Cell::Solid && cell(x, y - 1) == Cell::Air && cell(x + 1, y) == Cell::Solid &&
                           cell(x + 1, y - 1) == Cell::Air &&
                           !ledgeCell(x, y) && !ledgeCell(x + 1, y);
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
            bool ledge = ledgeCell(x, y);
            int top = y * kTile + 1 - static_cast<int>(origin.y);
            int left = x * kTile - static_cast<int>(origin.x);
            for (int b = 0; b < kTile; b += 2) {
                std::uint32_t h = hash2(x * kTile + b, y, 0xB1ADEu);
                int len = static_cast<int>(h % 5u);  // 0 to 4 px
                // Stone shelves carry only a little moss, mostly at the ends.
                if (ledge && (h % 3u) != 0) continue;
                if (ledge) len = std::min(len, 2);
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

void Tilemap::drawLedges(const Texture2D& stone, Vec2 origin, int viewW, int viewH) const {
    // Gothicvania Church floor pieces: three 48 px slabs whose top 22 px
    // are cut stone. Each ledge strings them along its width, ends trimmed
    // to a bevel so the shelf reads as one piece with a clear top edge.
    constexpr int kSlabX[3] = {0, 64, 128};
    constexpr int kSlabY = 168;
    constexpr int kSlabH = 22;
    for (const Ledge& l : ledges_) {
        float left = static_cast<float>(l.x0 * kTile) - origin.x;
        float right = static_cast<float>((l.x1 + 1) * kTile) - origin.x;
        float top = static_cast<float>(l.y * kTile - 2) - origin.y;
        if (right < -8.0f || left > static_cast<float>(viewW) + 8.0f || top > static_cast<float>(viewH) || top + 40.0f < 0.0f) continue;
        int piece = static_cast<int>(hash2(l.x0, l.y, 0x51ABu) % 3u);
        for (float x = left; x < right; x += 48.0f) {
            float w = std::min(48.0f, right - x);
            Rectangle src{static_cast<float>(kSlabX[piece]), static_cast<float>(kSlabY), w, static_cast<float>(kSlabH)};
            DrawTextureRec(stone, src, {x, top}, WHITE);
            piece = (piece + 1) % 3;
        }
    }
}

void Tilemap::drawGroundDetail(Vec2 origin, int viewW, int viewH, Color stone, Color stoneHi, Color root) const {
    int x0 = std::max(0, static_cast<int>(std::floor(origin.x / kTile)) - 1);
    int y0 = std::max(1, static_cast<int>(std::floor(origin.y / kTile)) - 1);
    int x1 = std::min(width_ - 1, x0 + viewW / kTile + 3);
    int y1 = std::min(height_ - 1, y0 + viewH / kTile + 3);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!looksSolid(x, y) || ledgeCell(x, y) || cell(x, y) == Cell::False) continue;
            int left = x * kTile - static_cast<int>(origin.x);
            if (looksSolid(x, y - 1) || thorn(x, y - 1)) continue;
            std::uint32_t h = hash2(x, y, 0x5701Eu);
            int surface = y * kTile + 2 - static_cast<int>(origin.y);
            if (h % 7u == 0) {
                // A half-buried stone, 4 to 7 px, lit on its upper left.
                int sx = left + 2 + static_cast<int>((h >> 5) % 10u);
                int w = 4 + static_cast<int>((h >> 9) % 4u);
                int sy = surface + 3 + static_cast<int>((h >> 12) % 4u);
                DrawRectangle(sx, sy, w, 3, stone);
                DrawRectangle(sx + 1, sy - 1, w - 2, 1, stone);
                DrawRectangle(sx + 1, sy - 1, std::max(1, w / 2), 1, stoneHi);
            } else if (h % 5u == 0) {
                // A root crossing the seam between two tiles, so the grid
                // stops reading as a grid.
                int rx = left + 8 + static_cast<int>((h >> 7) % 12u);
                int len = 8 + static_cast<int>((h >> 11) % 12u);
                int lean = (h & 0x10000u) ? 1 : -1;
                for (int k = 0; k < len; ++k) DrawRectangle(rx + (k * lean) / 3, surface + 4 + k / 2, 1, 1, root);
            }
        }
    }
}

void Tilemap::drawLedgeShade(Vec2 origin, int viewW, int viewH, Color shadow, Color root) const {
    // Under each shelf: a band of shadow that thins out downward (dithered,
    // so it stays on the pixel grid), chipped ends, and a few roots hanging
    // through from the soil above.
    for (const Ledge& l : ledges_) {
        int left = l.x0 * kTile - static_cast<int>(origin.x);
        int right = (l.x1 + 1) * kTile - static_cast<int>(origin.x);
        int base = l.y * kTile - 2 + 20 - static_cast<int>(origin.y);
        if (right < -8 || left > viewW + 8 || base - 24 > viewH || base + 20 < 0) continue;
        // A hanging mass of soil and roots under the stone, deepest in the
        // middle and thinning to the ends, its lower edge broken up per
        // column so it never reads as a ruled box.
        int span = right - left;
        int deepest = l.rows == 1 ? 7 : 12;
        for (int x = left + 1; x < right - 1; ++x) {
            float u = static_cast<float>(x - left) / static_cast<float>(std::max(1, span));
            float taper = 1.0f - std::pow(std::fabs(u * 2.0f - 1.0f), 2.2f);
            std::uint32_t h = hash2(x + static_cast<int>(origin.x), l.y, 0xD1EEu);
            int d = static_cast<int>(static_cast<float>(deepest) * taper) - static_cast<int>(h % 3u);
            if (d <= 0) continue;
            DrawRectangle(x, base, 1, d, shadow);
        }
        // Roots: one every 10 to 20 px, 4 to 16 px long, swaying not at all.
        int x = left + 6;
        std::uint32_t h = hash2(l.x0, l.y, 0x2007u);
        while (x < right - 6) {
            h = h * 1664525u + 1013904223u;
            int len = 4 + static_cast<int>((h >> 8) % 13u);
            int lean = (h & 1u) ? 1 : -1;
            for (int k = 0; k < len; ++k) DrawPixel(x + ((k * lean) / 6), base + k, root);
            if (len > 9) DrawPixel(x + ((len * lean) / 6) - lean, base + len - 3, root);
            x += 10 + static_cast<int>((h >> 16) % 11u);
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
            if (ledgeMask_.size() == visual_.size() && ledgeMask_[i]) continue;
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

namespace {

struct ViewCells {
    int x0, y0, x1, y1;
};

ViewCells visibleCells(Vec2 origin, int viewW, int viewH, int width, int height, int pad = 1) {
    int x0 = std::max(0, static_cast<int>(std::floor(origin.x / Tilemap::kTile)) - pad);
    int y0 = std::max(0, static_cast<int>(std::floor(origin.y / Tilemap::kTile)) - pad);
    int x1 = std::min(width - 1, static_cast<int>(std::floor((origin.x + static_cast<float>(viewW)) / Tilemap::kTile)) + pad);
    int y1 = std::min(height - 1, static_cast<int>(std::floor((origin.y + static_cast<float>(viewH)) / Tilemap::kTile)) + pad);
    return {x0, y0, x1, y1};
}

}  // namespace

void Tilemap::drawPitShade(Vec2 origin, int viewW, int viewH, Color shadow) const {
    ViewCells v = visibleCells(origin, viewW, viewH, width_, height_, 4);
    for (int x = v.x0; x <= v.x1; ++x) {
        for (int y = v.y0; y <= v.y1; ++y) {
            if (!thorn(x, y) || thorn(x, y - 1)) continue;
            // From the thorn bed up to three tiles, fading out, dithered on
            // alternate rows near the top so it stays on the pixel grid.
            int left = x * kTile - static_cast<int>(origin.x);
            int bottom = (y + 1) * kTile - static_cast<int>(origin.y);
            constexpr int kRise = 52;
            for (int k = 0; k < kRise; ++k) {
                float t = 1.0f - static_cast<float>(k) / static_cast<float>(kRise);
                auto a = static_cast<unsigned char>(static_cast<float>(shadow.a) * t * t);
                if (a < 6) continue;
                DrawRectangle(left, bottom - 1 - k, kTile, 1, Color{shadow.r, shadow.g, shadow.b, a});
            }
        }
    }
}

void Tilemap::drawUndersides(Vec2 origin, int viewW, int viewH, Color shadow, Color root) const {
    ViewCells v = visibleCells(origin, viewW, viewH, width_, height_);
    for (int y = v.y0; y <= v.y1; ++y) {
        for (int x = v.x0; x <= v.x1; ++x) {
            if (!looksSolid(x, y) || ledgeCell(x, y) || cell(x, y) == Cell::False) continue;
            if (y + 1 >= height_ || looksSolid(x, y + 1) || cell(x, y + 1) == Cell::Stone || cell(x, y + 1) == Cell::Log) continue;
            int left = x * kTile - static_cast<int>(origin.x);
            int base = (y + 1) * kTile - static_cast<int>(origin.y);
            bool openL = !looksSolid(x - 1, y), openR = !looksSolid(x + 1, y);
            // The lip: 1 to 5 px of soil per pixel column, shallower at an
            // open end so the corner is rounded off rather than square.
            for (int px = 0; px < kTile; ++px) {
                std::uint32_t h = hash2(x * kTile + px, y, 0x11D5u);
                int d = 1 + static_cast<int>(h % 4u) + ((h >> 5) % 5u == 0 ? 1 : 0);
                if (openL && px < 4) d = std::min(d, px / 2 + 1);
                if (openR && px > kTile - 5) d = std::min(d, (kTile - 1 - px) / 2 + 1);
                DrawRectangle(left + px, base, 1, d, shadow);
            }
            // Roots through the soil: one or two per tile, 4 to 15 px.
            std::uint32_t h = hash2(x, y, 0x2B07u);
            int count = 1 + static_cast<int>(h & 1u);
            for (int r = 0; r < count; ++r) {
                h = h * 1664525u + 1013904223u;
                int rx = left + 2 + static_cast<int>((h >> 8) % 12u);
                int len = 4 + static_cast<int>((h >> 16) % 12u);
                int lean = (h & 0x100u) ? 1 : -1;
                for (int k = 0; k < len; ++k) DrawPixel(rx + (k * lean) / 5, base + 2 + k, root);
                if (len > 9) DrawPixel(rx + (len * lean) / 5 + lean, base + len - 2, root);
            }
        }
    }
}

void Tilemap::drawLedgeChains(Vec2 origin, int viewW, int viewH, Color dark, Color light) const {
    (void)viewH;
    for (const Ledge& l : ledges_) {
        int top = l.y * kTile - 2 - static_cast<int>(origin.y);
        if (top < 0) continue;
        for (int end = 0; end < 2; ++end) {
            int x = (end == 0 ? l.x0 * kTile + 7 : (l.x1 + 1) * kTile - 8) - static_cast<int>(origin.x);
            if (x < -4 || x > viewW + 4) continue;
            // Oval links, alternately face-on and edge-on, from the top of
            // the view down to the slab; a ring bolted into the stone.
            int phase = static_cast<int>(origin.y) % 6;
            for (int y = -phase; y < top; y += 6) {
                if (((y + static_cast<int>(origin.y)) / 6) % 2 == 0) {
                    DrawRectangle(x - 1, y, 3, 1, dark);
                    DrawRectangle(x - 2, y + 1, 1, 3, dark);
                    DrawRectangle(x + 2, y + 1, 1, 3, dark);
                    DrawRectangle(x - 1, y + 4, 3, 1, dark);
                    DrawPixel(x - 1, y + 1, light);
                } else {
                    DrawRectangle(x, y, 1, 6, dark);
                    DrawPixel(x, y + 1, light);
                }
            }
            DrawRectangle(x - 2, top - 2, 5, 2, dark);
            DrawPixel(x - 1, top - 2, light);
        }
    }
}

void Tilemap::drawStone(Vec2 origin, int viewW, int viewH, Color outline, Color mortar, Color face0, Color faceAlt, Color light,
                        Color shadow, Color moss) const {
    struct {
        Color outline, mortar, face, faceAlt, light, shadow, moss;
    } c{outline, mortar, face0, faceAlt, light, shadow, moss};
    // Coursed masonry drawn per block, so piers of any height share one
    // bond: courses 8 px tall, blocks 9 to 16 px wide, staggered per course.
    // Each block is lit on its upper edge and shadowed on the lower right;
    // a capped top course and a dark outline where the stone meets air.
    ViewCells v = visibleCells(origin, viewW, viewH, width_, height_);
    for (int y = v.y0; y <= v.y1; ++y) {
        for (int x = v.x0; x <= v.x1; ++x) {
            if (cell(x, y) != Cell::Stone) continue;
            int left = x * kTile - static_cast<int>(origin.x), top = y * kTile - static_cast<int>(origin.y);
            bool capped = cell(x, y - 1) != Cell::Stone;
            bool openL = cell(x - 1, y) != Cell::Stone, openR = cell(x + 1, y) != Cell::Stone;
            DrawRectangle(left, top, kTile, kTile, c.mortar);
            for (int course = 0; course < 2; ++course) {
                int cy = top + course * 8;
                int worldRow = y * 2 + course;
                // Block seams in world space so neighbouring cells line up.
                int wx = x * kTile;
                int seam = static_cast<int>(hash2(worldRow, 0, 0xB10Cu) % 11u);
                int start = wx - ((wx - seam) % 13 + 13) % 13;
                for (int bx = start; bx < wx + kTile; ) {
                    int bw = 9 + static_cast<int>(hash2(bx, worldRow, 0x5EA1u) % 8u);
                    int x0 = std::max(bx, wx), x1 = std::min(bx + bw - 1, wx + kTile);
                    if (x1 > x0) {
                        std::uint32_t h = hash2(bx, worldRow, 0xFACEu);
                        Color face = h % 3u == 0 ? c.faceAlt : c.face;
                        int sx = x0 - static_cast<int>(origin.x);
                        int w = x1 - x0;
                        DrawRectangle(sx, cy, w, 7, face);
                        DrawRectangle(sx, cy, w, 1, c.light);
                        if (bx + bw - 1 <= wx + kTile) DrawRectangle(sx + w - 1, cy + 1, 1, 6, c.shadow);
                        DrawRectangle(sx, cy + 6, w, 1, c.shadow);
                        if (h % 7u == 0 && w > 6) {  // a crack
                            int kx = sx + 2 + static_cast<int>((h >> 4) % static_cast<unsigned>(w - 4));
                            DrawPixel(kx, cy + 2, c.shadow);
                            DrawPixel(kx + 1, cy + 3, c.shadow);
                            DrawPixel(kx + 1, cy + 4, c.shadow);
                        }
                    }
                    bx += bw;
                }
            }
            if (openL) DrawRectangle(left, top, 1, kTile, c.outline);
            if (openR) DrawRectangle(left + kTile - 1, top, 1, kTile, c.outline);
            if (capped) {
                // The coping: a slab 3 px proud on open sides, lit on top.
                int cl = left - (openL ? 2 : 0), cw = kTile + (openL ? 2 : 0) + (openR ? 2 : 0);
                DrawRectangle(cl, top - 2, cw, 5, c.outline);
                DrawRectangle(cl + (openL ? 1 : 0), top - 1, cw - (openL ? 1 : 0) - (openR ? 1 : 0), 3, c.face);
                DrawRectangle(cl + (openL ? 1 : 0), top - 1, cw - (openL ? 1 : 0) - (openR ? 1 : 0), 1, c.light);
                for (int px = 0; px < cw; ++px) {
                    std::uint32_t h = hash2(x * kTile + px, y, 0x305Bu);
                    if (h % 4u == 0) DrawRectangle(cl + px, top - 3 - static_cast<int>((h >> 4) % 2u), 1, 1 + static_cast<int>((h >> 4) % 2u), c.moss);
                }
            }
            if (cell(x, y + 1) == Cell::Air || thorn(x, y + 1)) DrawRectangle(left, top + kTile - 1, kTile, 1, c.outline);
        }
    }
}

void Tilemap::drawDeepDetail(Vec2 origin, int viewW, int viewH, Color stone, Color stoneHi, Color seam) const {
    // Deep in a bank the fill would read as a flat dark slab. Break it up
    // with slate stones bedded in the soil, a few strata seams and fine
    // roots, sparse enough to stay background.
    ViewCells v = visibleCells(origin, viewW, viewH, width_, height_);
    for (int y = v.y0; y <= v.y1; ++y) {
        for (int x = v.x0; x <= v.x1; ++x) {
            if (cell(x, y) != Cell::Solid || ledgeCell(x, y)) continue;
            bool deep = true;
            for (int k = 1; k <= 2 && deep; ++k) deep = looksSolid(x, y - k);
            if (!deep) continue;
            int left = x * kTile - static_cast<int>(origin.x), top = y * kTile - static_cast<int>(origin.y);
            std::uint32_t h = hash2(x, y, 0xDEE9u);
            if (h % 9u == 0) {
                // A bedded stone, 5 to 9 px, rounded, lit on top.
                int w = 5 + static_cast<int>((h >> 4) % 5u), hh = 3 + static_cast<int>((h >> 8) % 3u);
                int sx = left + static_cast<int>((h >> 11) % static_cast<unsigned>(kTile - w + 4)) - 2;
                int sy = top + 3 + static_cast<int>((h >> 15) % 8u);
                DrawRectangle(sx + 1, sy, w - 2, hh, stone);
                DrawRectangle(sx, sy + 1, w, hh - 2 > 0 ? hh - 2 : 1, stone);
                DrawRectangle(sx + 1, sy, std::max(1, w / 2), 1, stoneHi);
            } else if (h % 9u == 1 || h % 9u == 5) {
                // A seam of strata, a broken horizontal line across the cell.
                int sy = top + 4 + static_cast<int>((h >> 6) % 9u);
                for (int px = 0; px < kTile; ++px)
                    if (hash2(x * kTile + px, sy, 0x57A7u) % 5u != 0) DrawPixel(left + px, sy, seam);
            } else if (h % 9u == 2) {
                // A root thread wandering down.
                int rx = left + 3 + static_cast<int>((h >> 5) % 10u);
                for (int k = 0; k < 12; ++k) DrawPixel(rx + static_cast<int>(hash2(rx, k / 3, 0x7007u) % 3u) - 1, top + 2 + k, seam);
            }
        }
    }
}

void Tilemap::drawLogs(Vec2 origin, int viewW, int viewH, Color outline, Color bark, Color barkHi, Color heart, Color moss) const {
    ViewCells v = visibleCells(origin, viewW, viewH, width_, height_, 2);
    for (int y = v.y0; y <= v.y1; ++y) {
        int x = v.x0;
        while (cell(x - 1, y) == Cell::Log && x > 0) --x;
        for (; x <= v.x1; ++x) {
            if (cell(x, y) != Cell::Log) continue;
            int x0 = x;
            while (cell(x + 1, y) == Cell::Log) ++x;
            int x1 = x;
            int left = x0 * kTile - static_cast<int>(origin.x);
            int right = (x1 + 1) * kTile - static_cast<int>(origin.x);
            int top = y * kTile - 1 - static_cast<int>(origin.y);
            constexpr int kThick = 15;
            // Trunk: outline, bark, a lit upper band and grain lines.
            DrawRectangle(left + 3, top, right - left - 6, kThick, outline);
            DrawRectangle(left + 3, top + 1, right - left - 6, kThick - 2, bark);
            DrawRectangle(left + 3, top + 1, right - left - 6, 2, barkHi);
            for (int px = left + 4; px < right - 4; ++px) {
                std::uint32_t h = hash2(px + static_cast<int>(origin.x), y, 0x10C5u);
                if (h % 9u == 0) DrawRectangle(px, top + 4 + static_cast<int>((h >> 4) % 7u), 3 + static_cast<int>((h >> 8) % 6u), 1, outline);
                if (h % 4u == 0) DrawRectangle(px, top - 1 - static_cast<int>((h >> 12) % 2u), 1, 1 + static_cast<int>((h >> 14) % 2u), moss);
            }
            // Ends: the left one cut, showing rings; the right one snapped,
            // a jagged splinter edge.
            DrawRectangle(left, top + 1, 5, kThick - 2, outline);
            DrawRectangle(left + 1, top + 2, 4, kThick - 4, heart);
            DrawRectangle(left + 2, top + 5, 2, kThick - 10, barkHi);
            DrawPixel(left + 3, top + 7, outline);
            for (int k = 0; k < kThick; ++k) {
                int jag = static_cast<int>(hash2(x1, y * 31 + k, 0x5917u) % 4u);
                DrawRectangle(right - 4, top + k, 1 + jag, 1, k == 0 || k == kThick - 1 ? outline : bark);
                DrawPixel(right - 4 + jag, top + k, outline);
            }
            // A couple of broken branch stubs along the top.
            for (int sx = left + 18; sx < right - 18; sx += 26 + static_cast<int>(hash2(sx, y, 0x5B0Bu) % 20u)) {
                int lean = (hash2(sx, y, 0x1EA5u) & 1u) ? 1 : -1;
                for (int k = 0; k < 6; ++k) DrawRectangle(sx + (k * lean) / 2, top - k, 2, 1, k == 5 ? outline : bark);
            }
        }
    }
}

}  // namespace ss
