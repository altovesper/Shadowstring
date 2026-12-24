#pragma once

#include "core/Input.hpp"

namespace ss {

class AssetCache;
class AudioSystem;
class ContentDb;
class SaveSystem;
class SceneStack;
struct Settings;

// What the running game remembers across scenes: the save slot in use (0
// when saving is off, as in --world developer runs) and requests from the
// page around the canvas.
struct Session {
    int slot = 0;
    bool pauseRequested = false;  // the embedding page lost focus
    bool embed = false;
};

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
    SaveSystem& saves;
    Session& session;
    AudioSystem* audio = nullptr;  // null in tests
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
