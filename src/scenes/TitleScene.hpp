#pragma once

#include <memory>

#include "core/Scene.hpp"
#include "render/SpriteShader.hpp"
#include "world/Backdrop.hpp"

namespace ss {

class SpriteLibrary;

// Title: the Gloomwood backdrop drifting slowly, the name hung on crimson
// threads, and one prompt. Confirm starts the game.
class TitleScene final : public Scene {
public:
    TitleScene(SceneContext ctx, const SpriteLibrary& sprites);

    void tick(const InputFrame& input) override;
    void render(float alpha) override;
    float postFade() const override { return fade_; }

private:
    const SpriteLibrary& sprites_;
    std::unique_ptr<Backdrop> backdrop_;
    SpriteShader shader_;
    float camX_ = 0.0f;
    float prevCamX_ = 0.0f;
    int ticks_ = 0;
    float fade_ = 1.0f;
    bool leaving_ = false;
};

}  // namespace ss
