#pragma once

#include <memory>

#include "core/Scene.hpp"
#include "components/Animator.hpp"
#include "ui/Hud.hpp"
#include "world/WorldSim.hpp"

namespace ss {

class SpriteLibrary;

class WorldScene final : public Scene {
public:
    WorldScene(SceneContext ctx, const SpriteLibrary& sprites);

    void tick(const InputFrame& input) override;
    void render(float alpha) override;
    void renderScreen(const Viewport& vp) override;
    float postHurt() const override { return sim_->hurtPulse(); }
    float postFade() const override { return sim_->fade(); }

    const WorldSim& sim() const { return *sim_; }

private:
    std::unique_ptr<WorldSim> sim_;
    std::unique_ptr<Hud> hud_;
    const SpriteLibrary& sprites_;
    float lastAlpha_ = 0.0f;
    int areaTitleTicks_ = 0;

    void drawBossIntro();
    void drawRewardCard();
    void drawKelir(int x, int y, float alpha, const AnimClip* figure, int frame, bool flip, int strings);
};

}  // namespace ss
