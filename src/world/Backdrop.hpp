#pragma once

#include <string>
#include <vector>

#include "core/Math.hpp"
#include "core/Palette.hpp"
#include "data/Rows.hpp"

struct Texture;
typedef struct Texture Texture2D;

namespace ss {

class AssetCache;
class SpriteShader;

// One image strip in the backdrop. depthX 0 never moves with the camera,
// 1 moves with the play layer, above 1 passes in front of it.
class ParallaxLayer {
public:
    ParallaxLayer(const ParallaxLayerRow& row, const Texture2D* texture, float fogAmount);

    void tick(float dt) { scroll_ += row_->driftX * dt; }
    void draw(Vec2 camera, int viewW, int viewH, SpriteShader& shader, palette::Rgba fog) const;
    float depth() const { return row_->depthX; }

private:
    const ParallaxLayerRow* row_;
    const Texture2D* texture_;
    float fogAmount_;
    float scroll_ = 0.0f;
};

// The full stack behind (and one in front of) a room, with depth fog.
class Backdrop {
public:
    Backdrop(const BackdropRow& row, AssetCache& assets);

    void tick(float dt);
    void drawBehind(Vec2 camera, int viewW, int viewH, SpriteShader& shader) const;
    void drawFront(Vec2 camera, int viewW, int viewH, SpriteShader& shader) const;
    std::size_t layerCount() const { return layers_.size(); }
    const BackdropRow& row() const { return *row_; }

private:
    const BackdropRow* row_;
    std::vector<ParallaxLayer> layers_;
};

// Textures made in code at load time (no file, no licence entry needed).
const Texture2D* proceduralTexture(AssetCache& assets, const std::string& key);

}  // namespace ss
