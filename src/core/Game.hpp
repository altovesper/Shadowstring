#pragma once

#include <memory>
#include <string>

#include "core/FixedClock.hpp"
#include "core/Input.hpp"
#include "core/ResourceHandles.hpp"
#include "core/Scene.hpp"
#include "core/ScriptedInput.hpp"
#include "core/Settings.hpp"

namespace ss {

class AssetCache;
class AudioSystem;
class SaveSystem;
class ContentDb;
class SceneStack;
class SpriteLibrary;

struct GameOptions {
    std::string dataRoot = "gamedata/";
    int maxFrames = 0;           // 0 = run until closed; used for benchmarks
    bool startInWorld = false;
    bool debugOverlay = false;
    int captureFrame = 0;        // save a screenshot on this frame (desktop tooling)
    std::string captureFile;
    std::string inputScript;     // play a ScriptedInput file at a fixed 60 fps
    std::string startRoom;       // --room: start the world in this room
    bool devTools = false;
    bool embed = false;          // ?embed=1: the page shows click-to-play and pauses on blur
};

// The page asks the game to pause (embed mode, focus lost).
void requestPauseFromPage();

// Owns the window, the 480x270 target and every long-lived service, and
// runs the frame: poll input, advance the fixed clock, tick, render, upscale.
class Game {
public:
    explicit Game(GameOptions options);
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void run();
    void frame();  // one iteration; the web build calls this from the browser loop
    bool shouldClose() const;

private:
    Viewport computeViewport() const;
    void drawPost(const Viewport& vp);
    void publishStats();
    void pollAudioUnlock();

    GameOptions options_;
    Settings settings_;
    std::unique_ptr<AssetCache> assets_;
    std::unique_ptr<ContentDb> content_;
    std::unique_ptr<SpriteLibrary> sprites_;
    std::unique_ptr<SceneStack> scenes_;
    std::unique_ptr<SaveSystem> saves_;
    std::unique_ptr<AudioSystem> audio_;
    bool musicRequested_ = false;
    Session session_;
    bool settingsLoaded_ = false;
    std::unique_ptr<RenderTarget> target_;
    const Shader* post_ = nullptr;
    int locPostHurt_ = -1, locPostFade_ = -1, locPostRes_ = -1, locPostVignette_ = -1;
    InputMapper input_;
    std::unique_ptr<ScriptedInput> script_;
    int scriptTick_ = 0;
    FixedClock clock_;
    int frames_ = 0;
    double frameMsSum_ = 0.0;
    double worstFrameMs_ = 0.0;
};

}  // namespace ss
