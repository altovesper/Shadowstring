#pragma once

#include "core/Palette.hpp"

struct Texture;
typedef struct Texture Texture2D;
struct Shader;

namespace ss {

class AssetCache;

// Per-draw look of a sprite: area palette mapping (luminance into the
// area's 8-step LUT), a mix toward a flat colour (hit flash, fog, silhouette)
// and the option to hide the white slash crescent baked into hero sheets.
struct SpriteFx {
    bool palette = false;
    float mix = 0.0f;
    palette::Rgba mixColor = palette::Bone;
    bool hideArc = false;
    float paletteGain = 1.0f;
    float maxLevel = 7.0f;  // the play layer stops at level 5 so actors stay brighter
};

class SpriteShader {
public:
    void load(AssetCache& assets);
    bool valid() const { return shader_ != nullptr; }
    void setLut(const Texture2D* lut) { lut_ = lut; }
    void begin();
    void end();
    void apply(const SpriteFx& fx);  // flushes the batch before changing uniforms
    void reset() { apply(SpriteFx{}); }

private:
    const Shader* shader_ = nullptr;
    const Texture2D* lut_ = nullptr;
    int locLut_ = -1, locUsePalette_ = -1, locMix_ = -1, locMixColor_ = -1, locHideArc_ = -1, locGain_ = -1, locMaxLevel_ = -1;
    bool active_ = false;
};

}  // namespace ss
