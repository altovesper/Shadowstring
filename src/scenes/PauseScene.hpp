#pragma once

#include <functional>
#include <vector>

#include "core/Scene.hpp"
#include "ui/Menu.hpp"

namespace ss {

class WorldSim;

// Over the world, dimmed to 70% ink: Lanjutkan, Peta, Pengaturan, Keluar ke
// judul. The settings page edits reduced motion, screen shake and volume
// (kept for later; this build has no sound), and writes them on the way out.
class PauseScene final : public Scene {
public:
    // `quitToTitle` saves and swaps the world for the title.
    PauseScene(SceneContext ctx, const WorldSim& sim, std::function<void()> quitToTitle);

    void tick(const InputFrame& input) override;
    void render(float alpha) override;
    bool isOverlay() const override { return true; }

private:
    enum class Page { Main, Settings, ConfirmQuit };
    std::vector<MenuItem> items() const;
    void saveSettings();

    const WorldSim& sim_;
    std::function<void()> quitToTitle_;
    Page page_ = Page::Main;
    int selected_ = 0;
    int ticks_ = 0;
};

// The map: rooms the hero has seen (or bought the map for) as blocks with
// their doors, where the hero stands, campfires, sealed ways, and the boss
// thread over an arena whose boss still lives.
class MapScene final : public Scene {
public:
    MapScene(SceneContext ctx, const WorldSim& sim);

    void tick(const InputFrame& input) override;
    void render(float alpha) override;
    bool isOverlay() const override { return true; }

private:
    const WorldSim& sim_;
    int ticks_ = 0;
};

}  // namespace ss
