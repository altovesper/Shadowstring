#pragma once

#include <cmath>

#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"

struct Texture;
typedef struct Texture Texture2D;
struct Color;

namespace ss {

// Collision grid plus its autotiled look. Collision is a plain solid/air
// grid; the visuals are derived from it so art never drifts from physics.
class Tilemap {
public:
    static constexpr int kTile = 16;

    // What a cell is. Collision sees Solid, Stone and Log alike; the look
    // draws Solid (and False walls) as earth, Stone as cut masonry and Log as
    // a fallen trunk, and Thorn cells hurt whoever falls into them.
    enum class Cell : std::uint8_t { Air, Solid, Thorn, False, Stone, Log };

    Tilemap() = default;
    Tilemap(int width, int height, std::vector<std::uint8_t> solid);
    static Tilemap fromRows(const std::vector<std::string>& rows);

    int width() const { return width_; }
    int height() const { return height_; }
    float pixelWidth() const { return static_cast<float>(width_ * kTile); }
    float pixelHeight() const { return static_cast<float>(height_ * kTile); }

    // Outside the grid: walls left/right and floor below are solid, the sky is open.
    bool solid(int tx, int ty) const;
    Cell cell(int tx, int ty) const;
    bool thorn(int tx, int ty) const { return cell(tx, ty) == Cell::Thorn; }
    // Drawn as earth: earth tiles and false walls (not stone, not logs).
    bool looksSolid(int tx, int ty) const;
    // True when the box overlaps the sharp lower part of a thorn cell.
    bool touchesThorns(const Rect& box) const;
    bool hasFalseWalls() const { return falseCount_ > 0; }
    // Fades false walls the hero stands inside (0 = hidden, 1 = revealed).
    void setFalseReveal(float amount) { falseReveal_ = amount; }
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

    // A ledge: a thin block floating free of the walls and the floor, drawn
    // as a stone shelf with a hard top edge instead of a lump of earth.
    struct Ledge {
        int x0 = 0;  // first and last tile column
        int x1 = 0;
        int y = 0;   // top tile row
        int rows = 1;
    };

    void buildVisuals(std::uint32_t seed);
    const std::vector<Ledge>& ledges() const { return ledges_; }
    bool ledgeCell(int tx, int ty) const;
    const std::vector<Decor>& decor() const { return decor_; }
    // `falseWalls`: false: everything but false walls; true: only false
    // walls, drawn over the entities so what hides behind them stays hidden.
    void draw(const Texture2D& sheet, Vec2 origin, int viewW, int viewH, bool falseWalls = false) const;
    bool falseAt(Vec2 p) const {
        return cell(static_cast<int>(std::floor(p.x / kTile)), static_cast<int>(std::floor(p.y / kTile))) == Cell::False;
    }
    float falseReveal() const { return falseReveal_; }
    void drawDecor(const Texture2D& sheet, Vec2 origin, bool front) const;
    void drawGrass(Vec2 origin, int viewW, int viewH, Color dark, Color light) const;
    // Stone slabs from the Gothicvania Church sheet (through the palette
    // shader), then the underside: shadow and hanging roots, in code.
    void drawLedges(const Texture2D& stone, Vec2 origin, int viewW, int viewH) const;
    void drawLedgeShade(Vec2 origin, int viewW, int viewH, Color shadow, Color root) const;
    // Breaks the sheet's repeat on open ground: stones and roots scattered
    // off the tile grid, crossing the seams between tiles.
    void drawGroundDetail(Vec2 origin, int viewW, int viewH, Color stone, Color stoneHi, Color root) const;
    void drawThorns(Vec2 origin, int viewW, int viewH, Color dark, Color mid, Color tip) const;
    // A gully of shadow rising from every thorn bed, so a pit reads as a pit
    // and not as a strip of the painted sky with spikes in it.
    void drawPitShade(Vec2 origin, int viewW, int viewH, Color shadow) const;
    // Earth with open air below (an overhang, a cliff's lip): a ragged lip
    // of dark soil and roots hanging through, instead of a ruled edge.
    void drawUndersides(Vec2 origin, int viewW, int viewH, Color shadow, Color root) const;
    // Stone ledges hang from the canopy on two chains, like the cages: the
    // dalang's stage is strung up, nothing floats unheld.
    void drawLedgeChains(Vec2 origin, int viewW, int viewH, Color dark, Color light) const;
    // Cut stone ('S'): piers and broken walls, coursed blocks drawn in code
    // from the area palette with a coping on top and moss along it.
    void drawStone(Vec2 origin, int viewW, int viewH, Color outline, Color mortar, Color face, Color faceAlt, Color light,
                   Color shadow, Color moss) const;
    // Inside a bank, far from its surface: bedded stones, strata, roots.
    void drawDeepDetail(Vec2 origin, int viewW, int viewH, Color stone, Color stoneHi, Color seam, Color bone) const;
    // Earth darkens with depth under its own surface.
    void drawEarthFade(Vec2 origin, int viewW, int viewH, Color dark, Color root) const;
    // Side faces of banks: shading down the edge pieces, bedded stones,
    // hanging roots and moss, grass over the top corners.
    void drawEarthFaces(Vec2 origin, int viewW, int viewH, Color fade, Color rim, Color rock, Color rockHi, Color grassDark,
                        Color grassLight, Color moss, Color root) const;
    // Fallen logs ('L'): each run of log cells is one trunk, drawn in code
    // from the area palette with bark, a cut end showing rings, stubs and moss.
    void drawLogs(Vec2 origin, int viewW, int viewH, Color outline, Color bark, Color barkHi, Color heart, Color moss) const;
    // Opens or closes a tile at run time (the arena gate).
    void setSolid(int tx, int ty, bool solid);
    // Rows where the left or right wall beyond the grid is open (a room link).
    void setEdgeOpen(bool rightEdge, int rowFrom, int rowTo, bool open);

private:
    void findLedges();

    int width_ = 0;
    int height_ = 0;
    std::vector<std::uint8_t> solid_;
    std::vector<std::uint8_t> cells_;   // Cell per tile
    int falseCount_ = 0;
    float falseReveal_ = 0.0f;
    std::vector<std::int16_t> visual_;  // tile index or -1
    std::vector<std::int16_t> cap_;
    std::vector<std::uint8_t> flip_;    // mirrored tiles, per column
    std::vector<std::int16_t> depth_;   // rows under the surface, as the tiles are banded
    std::vector<std::uint8_t> openLeft_;   // per row
    std::vector<std::uint8_t> openRight_;
    std::vector<Decor> decor_;
    std::vector<std::uint8_t> ledgeMask_;
    std::vector<Ledge> ledges_;
};

}  // namespace ss
