#pragma once

#include "core/Input.hpp"

namespace ss {

class AssetCache;
class ContentDb;
class SceneStack;
struct Settings;

// Where the 480x270 view lands on the real screen.
struct Viewport {
    float x = 0.0f;
    float y = 0.0f;
    float scale = 1.0f;
    int screenW = 0;
    int screenH = 0;
};

struct SceneContext {
    AssetCache& assets;
    const ContentDb& content;
    Settings& settings;
    SceneStack& scenes;
};

class Scene {
public:
    explicit Scene(SceneContext ctx) : ctx_(ctx) {}
    virtual ~Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    virtual void onEnter() {}
    virtual void onExit() {}
    virtual void tick(const InputFrame& input) = 0;
    virtual void render(float alpha) = 0;  // into the 480x270 target
    virtual void renderScreen(const Viewport&) {}  // full resolution, after upscale
    virtual bool isOverlay() const { return false; }
    // Values for the full-screen post pass (vignette, hurt edge, fade).
    virtual float postHurt() const { return 0.0f; }
    virtual float postFade() const { return 0.0f; }

protected:
    SceneContext ctx_;
};

}  // namespace ss
