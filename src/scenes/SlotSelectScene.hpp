#pragma once

#include <array>
#include <memory>

#include "core/Random.hpp"
#include "core/Scene.hpp"
#include "fx/Particles.hpp"
#include "data/SaveSystem.hpp"
#include "render/SpriteShader.hpp"
#include "world/Backdrop.hpp"

namespace ss {

class SpriteLibrary;

// After the title: three save slots in the left column, each with where the
// hero last rested, play time, Keping, powers and the date. Confirm loads or
// starts a slot; Delete (gamepad Y) asks before erasing one.
class SlotSelectScene final : public Scene {
public:
    SlotSelectScene(SceneContext ctx, const SpriteLibrary& sprites);

    void tick(const InputFrame& input) override;
    void render(float alpha) override;
    float postFade() const override { return fade_; }

private:
    void refresh();
    void start(int slot);
    void drawSlot(int index, int x, int y, int w, bool on, float sway);
    void drawRestingHero(int x, int y, float alpha);

    const SpriteLibrary& sprites_;
    std::unique_ptr<Backdrop> backdrop_;
    SpriteShader shader_;
    std::array<SaveSystem::LoadResult, kSlotCount> slots_{};
    bool loaded_ = false;
    int selected_ = 0;
    bool confirmDelete_ = false;
    int deleteChoice_ = 0;  // 0 keep, 1 erase
    int ticks_ = 0;
    float camX_ = 0.0f;
    float prevCamX_ = 0.0f;
    float fade_ = 1.0f;
    // The camp fire's own flames, from the in-game particle system.
    ParticleSystem fire_;
    Rng fireRng_{0xF1AEu};
    Vec2 firePos_{};
    int leaving_ = -1;      // slot being opened, while fading out
    bool backToTitle_ = false;
};

}  // namespace ss
