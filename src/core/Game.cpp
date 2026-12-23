#include "core/Game.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "audio/AudioSystem.hpp"
#include "core/AssetCache.hpp"
#include "core/SceneStack.hpp"
#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "data/SaveSystem.hpp"
#include "scenes/SlotSelectScene.hpp"
#include "factories/SpriteLibrary.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "scenes/TitleScene.hpp"
#include "scenes/WorldScene.hpp"
#include "ui/DebugOverlay.hpp"
#include "ui/Text.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
// EM_ASM bodies use $0, $1 for arguments.
#pragma clang diagnostic ignored "-Wdollar-in-identifier-extension"
#endif

namespace ss {
namespace {

constexpr int kViewW = tuning::kViewW;
constexpr int kViewH = tuning::kViewH;

bool gPausePending = false;

void mountSaves() {
#if defined(__EMSCRIPTEN__)
    // Saves live in /saves, backed by IndexedDB. The first sync pulls the
    // stored slots in; the slot screen waits for it (SaveStorage::ready).
    EM_ASM({
        try {
            FS.mkdir('/saves');
            FS.mount(IDBFS, {}, '/saves');
            Module.ssSavesMounted = true;
            FS.syncfs(true, function (err) { Module.ssSavesReady = true; Module.ssSaveError = err ? String(err) : ""; });
        } catch (e) {
            Module.ssSavesReady = true;
            Module.ssSaveError = String(e);
        }
    });
#endif
}

bool systemPrefersReducedMotion() {
#if defined(__EMSCRIPTEN__)
    return EM_ASM_INT({ return window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches ? 1 : 0; }) != 0;
#else
    return false;
#endif
}

}  // namespace

void requestPauseFromPage() { gPausePending = true; }

void Game::pollAudioUnlock() {
#if defined(__EMSCRIPTEN__)
    // Music is not in index.data: fetch it once the first frames are up,
    // in the order it is heard (camp, forest, boss), straight into the
    // virtual file system where LoadMusicStream finds it.
    if (!musicRequested_ && frames_ > 2) {
        musicRequested_ = true;
        std::vector<std::string> tracks;
        for (const auto& [id, area] : content_->areas())
            if (!area.musicTrack.empty()) tracks.push_back(area.musicTrack);
        for (const auto& [id, boss] : content_->bosses())
            if (!boss.musicTrack.empty()) tracks.push_back(boss.musicTrack);
        std::sort(tracks.begin(), tracks.end(), [](const std::string& a, const std::string& b) {
            auto rank = [](const std::string& s) { return s.find("hub") != std::string::npos ? 0 : s.find("boss") != std::string::npos ? 2 : 1; };
            return rank(a) < rank(b);
        });
        std::string list;
        for (const std::string& t : tracks) list += t + "\n";
        EM_ASM({
            var root = UTF8ToString($0);
            var paths = UTF8ToString($1).split("\n").filter(function (p) { return p.length > 0; });
            (async function () {
                for (var i = 0; i < paths.length; i++) {
                    try {
                        var res = await fetch("stream/" + paths[i]);
                        if (!res.ok) continue;
                        var bytes = new Uint8Array(await res.arrayBuffer());
                        var full = root + paths[i];
                        FS.mkdirTree(full.substring(0, full.lastIndexOf("/")));
                        FS.writeFile(full, bytes);
                    } catch (e) { /* offline: the game stays silent rather than failing */ }
                }
            })();
        }, options_.dataRoot.c_str(), list.c_str());
    }
    // The page sets this flag on the first click, tap or key (web/shell.html);
    // opening the audio device any earlier makes the browser warn about autoplay.
    if (!audio_->ready() && EM_ASM_INT({ return Module.ssAudioUnlocked ? 1 : 0; }) != 0) audio_->unlock();
#endif
}

Game::Game(GameOptions options) : options_(std::move(options)) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
#if !defined(__EMSCRIPTEN__)
    SetTraceLogLevel(LOG_WARNING);
#else
    SetTraceLogLevel(LOG_NONE);
#endif
    InitWindow(kViewW * 3, kViewH * 3, "Shadowstring");
    SetExitKey(KEY_NULL);  // Esc goes back to the title instead of quitting
    SetWindowMinSize(kViewW, kViewH);
#if !defined(__EMSCRIPTEN__)
    SetTargetFPS(0);
#endif
    settings_.reducedMotion = systemPrefersReducedMotion();
    settings_.debugOverlay = options_.debugOverlay;
    settings_.devTools = options_.devTools;
    if (!options_.startRoom.empty()) settings_.startRoom = options_.startRoom;
    if (!options_.inputScript.empty()) {
        script_ = std::make_unique<ScriptedInput>(ScriptedInput::fromFile(options_.inputScript));
        options_.startInWorld = true;
    }

    assets_ = std::make_unique<AssetCache>(options_.dataRoot);
    content_ = std::make_unique<ContentDb>(ContentDb::loadFromDirectory(options_.dataRoot + "content/"));
    content_->validate();
    sprites_ = std::make_unique<SpriteLibrary>(*assets_);
    loadFonts(options_.dataRoot);
    scenes_ = std::make_unique<SceneStack>();
    mountSaves();
    saves_ = std::make_unique<SaveSystem>(makePlatformStorage());
    audio_ = std::make_unique<AudioSystem>(options_.dataRoot, settings_);
#if !defined(__EMSCRIPTEN__)
    // Desktop has no autoplay rule; scripted captures stay silent.
    if (!script_) audio_->unlock();
#endif
    session_.embed = options_.embed;
    target_ = std::make_unique<RenderTarget>(LoadRenderTexture(kViewW, kViewH));
    SetTextureFilter(target_->get().texture, TEXTURE_FILTER_POINT);

    post_ = assets_->shader("shaders/post.fs");
    if (post_ != nullptr) {
        locPostHurt_ = GetShaderLocation(*post_, "hurt");
        locPostFade_ = GetShaderLocation(*post_, "fade");
        locPostRes_ = GetShaderLocation(*post_, "resolution");
        locPostVignette_ = GetShaderLocation(*post_, "vignette");
    }

    SceneContext ctx{*assets_, *content_, settings_, *scenes_, *saves_, session_, audio_.get()};
    if (options_.startInWorld) {
        scenes_->push(std::make_unique<WorldScene>(ctx, *sprites_));
    } else {
        scenes_->push(std::make_unique<TitleScene>(ctx, *sprites_));
    }
    scenes_->applyPending();
}

Game::~Game() {
    // GPU resources must go before the context they belong to; the scenes
    // hold event subscriptions into the audio system, so they go first.
    scenes_.reset();
    audio_.reset();
    sprites_.reset();
    target_.reset();
    assets_.reset();
    unloadFonts();
    CloseWindow();
}

bool Game::shouldClose() const {
    if (script_ && script_->quitDue(scriptTick_)) return true;
    return WindowShouldClose() || (options_.maxFrames > 0 && frames_ >= options_.maxFrames) || scenes_->empty();
}

Viewport Game::computeViewport() const {
    Viewport vp;
    vp.screenW = GetScreenWidth();
    vp.screenH = GetScreenHeight();
    // Whole-number scale keeps every art pixel the same size; the rest is
    // letterbox. On small screens (phones, embeds) that would waste too much
    // of the screen, so the view fills it instead and a few pixels double.
    float fit = std::min(static_cast<float>(vp.screenW) / kViewW, static_cast<float>(vp.screenH) / kViewH);
    int whole = std::max(1, static_cast<int>(fit));
    vp.scale = static_cast<float>(whole) < fit * 0.8f ? fit : static_cast<float>(whole);
    vp.x = std::floor((static_cast<float>(vp.screenW) - kViewW * vp.scale) * 0.5f);
    vp.y = std::floor((static_cast<float>(vp.screenH) - kViewH * vp.scale) * 0.5f);
    return vp;
}

void Game::frame() {
    double frameStart = GetTime();
    input_.poll();
    if (!settingsLoaded_ && saves_->ready()) {
        // Stored settings win over the defaults, once storage is readable.
        settingsLoaded_ = true;
        if (auto data = saves_->storage().read(kSettingsFile)) decodeSettings(*data, settings_);
    }
    if (gPausePending) {
        gPausePending = false;
        session_.pauseRequested = true;
    }
    pollAudioUnlock();
    if (IsKeyPressed(KEY_F1)) settings_.debugOverlay = !settings_.debugOverlay;
    if (IsKeyPressed(KEY_F2)) settings_.reducedMotion = !settings_.reducedMotion;
#if !defined(__EMSCRIPTEN__)
    if (IsKeyPressed(KEY_F11) || (IsKeyPressed(KEY_ENTER) && (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)))) ToggleBorderlessWindowed();
#endif

    double tickStart = GetTime();
    // A script runs at a fixed 60 fps so its captures are repeatable.
    int steps = clock_.advance(script_ ? 1.0 / 60.0 : GetFrameTime());
    for (int i = 0; i < steps; ++i) {
        InputFrame in = script_ ? script_->sample(scriptTick_++) : input_.sample();
        scenes_->tick(in);
        scenes_->applyPending();
        if (scenes_->empty()) return;
    }
    session_.pauseRequested = false;  // only the world acts on it, in this frame
    double tickEnd = GetTime();

    // Overlays (pause, map) muffle the music under them.
    if (Scene* top = scenes_->top()) audio_->setMuffled(top->isOverlay());
    audio_->update(GetFrameTime());

    float alpha = clock_.alpha();
    BeginTextureMode(target_->get());
    scenes_->render(alpha);
    EndTextureMode();

    Viewport vp = computeViewport();
    BeginDrawing();
    ClearBackground(BLACK);
    drawPost(vp);
    scenes_->renderScreen(vp);
    if (options_.captureFrame > 0 && frames_ == options_.captureFrame) TakeScreenshot(options_.captureFile.c_str());
    if (script_)
        for (const std::string& shot : script_->shotsDue(scriptTick_)) TakeScreenshot(shot.c_str());
    EndDrawing();
    double renderEnd = GetTime();

    FrameStats& s = frameStats();
    s.updateMs = static_cast<float>((tickEnd - tickStart) * 1000.0);
    s.renderMs = static_cast<float>((renderEnd - tickEnd) * 1000.0);
    s.frameMs = GetFrameTime() * 1000.0f;
    s.ticksThisFrame = steps;
    s.fps = GetFPS();
    double work = (renderEnd - frameStart) * 1000.0;
    if (frames_ > 30) {
        frameMsSum_ += work;
        worstFrameMs_ = std::max(worstFrameMs_, work);
    }
    ++frames_;
    publishStats();
}

void Game::drawPost(const Viewport& vp) {
    Scene* top = scenes_->top();
    float hurt = top != nullptr ? top->postHurt() : 0.0f;
    float fade = top != nullptr ? top->postFade() : 0.0f;
    const Texture2D& tex = target_->get().texture;
    // Render textures are stored upside down; a negative height flips them.
    Rectangle src{0.0f, 0.0f, static_cast<float>(tex.width), -static_cast<float>(tex.height)};
    Rectangle dst{vp.x, vp.y, kViewW * vp.scale, kViewH * vp.scale};
    if (post_ != nullptr) {
        float res[2] = {static_cast<float>(kViewW), static_cast<float>(kViewH)};
        float vignette = 0.42f;
        SetShaderValue(*post_, locPostHurt_, &hurt, SHADER_UNIFORM_FLOAT);
        SetShaderValue(*post_, locPostFade_, &fade, SHADER_UNIFORM_FLOAT);
        SetShaderValue(*post_, locPostRes_, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(*post_, locPostVignette_, &vignette, SHADER_UNIFORM_FLOAT);
        BeginShaderMode(*post_);
    }
    DrawTexturePro(tex, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
    if (post_ != nullptr) EndShaderMode();
}

void Game::publishStats() {
#if defined(__EMSCRIPTEN__)
    // Read by the browser test harness (tools/web_check.cjs).
    if (frames_ % 30 != 0) return;
    double avg = frames_ > 31 ? frameMsSum_ / static_cast<double>(frames_ - 31) : 0.0;
    EM_ASM({ window.__shadowstats = ({frames: $0, avgWorkMs: $1, worstWorkMs: $2, fps: $3, ticks: $4}); }, frames_, avg,
           worstFrameMs_, GetFPS(), static_cast<double>(clock_.ticks()));
    EM_ASM({ window.__shadowaudio = ({ready: $0 != 0, track: UTF8ToString($1), voices: $2}); }, audio_->ready() ? 1 : 0,
           audio_->currentTrack().c_str(), audio_->voicesPlaying());
#endif
}

void Game::run() {
#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop_arg([](void* self) { static_cast<Game*>(self)->frame(); }, this, 0, true);
#else
    while (!shouldClose()) frame();
    if (frames_ > 31) {
        TraceLog(LOG_WARNING, "frames %d, average work %.3f ms, worst %.3f ms", frames_,
                 frameMsSum_ / static_cast<double>(frames_ - 31), worstFrameMs_);
    }
#endif
}

}  // namespace ss
