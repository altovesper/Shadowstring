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
    // With a save, the world starts at its campfire; without one (a new
    // slot, or a developer run) it starts in Settings::startRoom.
    WorldScene(SceneContext ctx, const SpriteLibrary& sprites, const SaveData* save = nullptr);

    void tick(const InputFrame& input) override;
    void render(float alpha) override;
    void renderScreen(const Viewport& vp) override;
    float postHurt() const override { return sim_->hurtPulse(); }
    float postFade() const override { return sim_->fade(); }

    const WorldSim& sim() const { return *sim_; }

private:
    std::unique_ptr<WorldSim> sim_;
    // Declared after sim_ so they unsubscribe before its bus goes away.
    std::vector<Subscription> audioSubs_;
    std::unique_ptr<Hud> hud_;
    const SpriteLibrary& sprites_;
    float lastAlpha_ = 0.0f;
    int areaTitleTicks_ = 0;
    std::string lastArea_;
    int savedTicks_ = -1;  // the quiet "Disimpan" line after a rest

    void saveNow(bool announce);
    void driveAudio();
    std::string musicFor() const;
    void quitToTitle();
    void drawPrompt();
    void drawNotice();
    void drawBossIntro();
    void drawRewardCard();
    void drawKelir(int x, int y, float alpha, const AnimClip* figure, int frame, bool flip, int strings);
};

}  // namespace ss
