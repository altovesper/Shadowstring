#include "render/SpriteShader.hpp"

#include "core/AssetCache.hpp"
#include "raylib.h"
#include "rlgl.h"

namespace ss {

void SpriteShader::load(AssetCache& assets) {
    shader_ = assets.shader("shaders/sprite.fs");
    if (shader_ == nullptr || !IsShaderValid(*shader_)) {
        shader_ = nullptr;
        return;
    }
    locLut_ = GetShaderLocation(*shader_, "lut");
    locUsePalette_ = GetShaderLocation(*shader_, "usePalette");
    locMix_ = GetShaderLocation(*shader_, "mixAmount");
    locMixColor_ = GetShaderLocation(*shader_, "mixColor");
    locBoneWhites_ = GetShaderLocation(*shader_, "boneWhites");
    locGain_ = GetShaderLocation(*shader_, "paletteGain");
    locMaxLevel_ = GetShaderLocation(*shader_, "maxLevel");
}

void SpriteShader::begin() {
    if (shader_ == nullptr) return;
    BeginShaderMode(*shader_);
    active_ = true;
    apply(SpriteFx{});
}

void SpriteShader::end() {
    if (shader_ == nullptr) return;
    EndShaderMode();
    active_ = false;
}

void SpriteShader::apply(const SpriteFx& fx) {
    if (shader_ == nullptr || !active_) return;
    // Uniforms apply to the whole pending batch, so draw what is queued first.
    rlDrawRenderBatchActive();
    float usePalette = fx.palette && lut_ != nullptr ? 1.0f : 0.0f;
    float mix = fx.mix;
    float color[3] = {fx.mixColor.r / 255.0f, fx.mixColor.g / 255.0f, fx.mixColor.b / 255.0f};
    float bone = fx.boneWhites ? 1.0f : 0.0f;
    SetShaderValue(*shader_, locUsePalette_, &usePalette, SHADER_UNIFORM_FLOAT);
    SetShaderValue(*shader_, locMix_, &mix, SHADER_UNIFORM_FLOAT);
    SetShaderValue(*shader_, locMixColor_, color, SHADER_UNIFORM_VEC3);
    SetShaderValue(*shader_, locBoneWhites_, &bone, SHADER_UNIFORM_FLOAT);
    SetShaderValue(*shader_, locGain_, &fx.paletteGain, SHADER_UNIFORM_FLOAT);
    SetShaderValue(*shader_, locMaxLevel_, &fx.maxLevel, SHADER_UNIFORM_FLOAT);
    if (lut_ != nullptr) SetShaderValueTexture(*shader_, locLut_, *lut_);
}

}  // namespace ss
