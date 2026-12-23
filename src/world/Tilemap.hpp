#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"

struct Texture;
typedef struct Texture Texture2D;

namespace ss {

// Collision grid plus its autotiled look. Collision is a plain solid/air
// grid; the visuals are derived from it so art never drifts from physics.
class Tilemap {
public:
    static constexpr int kTile = 16;

    Tilemap() = default;
    Tilemap(int width, int height, std::vector<std::uint8_t> solid);
    static Tilemap fromRows(const std::vector<std::string>& rows);

    int width() const { return width_; }
    int height() const { return height_; }
    float pixelWidth() const { return static_cast<float>(width_ * kTile); }
    float pixelHeight() const { return static_cast<float>(height_ * kTile); }

    // Outside the grid: walls left/right and floor below are solid, the sky is open.
    bool solid(int tx, int ty) const;
    bool regionFree(const Rect& box) const;
    // Solid tiles stacked directly above (0 = this tile is a top surface).
    int depthBelowSurface(int tx, int ty) const;

    struct Decor {
        int tile = 0;     // top-left tile index in the sheet
        int tilesW = 1;
        int tilesH = 1;
        float x = 0.0f;   // pixel position of the decor's bottom-left
        float y = 0.0f;
        bool front = false;
    };

    void buildVisuals(std::uint32_t seed);
    const std::vector<Decor>& decor() const { return decor_; }
    void draw(const Texture2D& sheet, Vec2 origin, int viewW, int viewH) const;
    void drawDecor(const Texture2D& sheet, Vec2 origin, bool front) const;

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<std::uint8_t> solid_;
    std::vector<std::int16_t> visual_;  // tile index or -1
    std::vector<std::int16_t> cap_;     // edge piece drawn in an air cell
    std::vector<Decor> decor_;
};

}  // namespace ss
