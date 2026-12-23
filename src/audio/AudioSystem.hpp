#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/EventBus.hpp"
#include "core/Math.hpp"

namespace ss {

struct Settings;

// Every sound the game makes, by meaning rather than by file. A cue owns
// one to three recorded variants; AudioSystem picks one at random.
enum class Sfx : std::uint8_t {
    Slash,
    HitFlesh,
    HitArmor,
    EnemyDeath,
    PlayerHurt,
    Jump,
    Land,
    Dash,
    Step,
    Heal,
    Pickup,
    Coin,
    DoorOpen,
    DoorClose,
    DoorSeal,
    CampfireLight,
    StringSnap,
    StringStrain,
    BossImpact,
    UiMove,
    UiConfirm,
    UiBack,
    UiOpen,
    UiClose,
    UiError,
    UiPage,
    Count
};

// How a cue is played. Kept as data so the mix can be read in one table
// (AudioSystem.cpp, kCues) and checked by the tests.
struct CueSpec {
    std::array<const char*, 3> files{};  // under assets/sfx/, without ".ogg"; null ends the list
    float gain = 1.0f;
    float pitchJitter = 0.0f;  // +- this fraction, per play
    int voices = 2;            // the most copies sounding at once
    int minGapMs = 0;          // a new play inside this gap is dropped
};
const CueSpec& cueSpec(Sfx cue);

// Pure voice bookkeeping, separate from raylib so the anti-spam rules can be
// unit-tested without an audio device.
class VoiceGate {
public:
    // May `cue` start now? `playing` is how many of its voices still sound.
    bool allow(Sfx cue, double nowMs, int playing) const;
    void started(Sfx cue, double nowMs) { last_[static_cast<std::size_t>(cue)] = nowMs; }

private:
    std::array<double, static_cast<std::size_t>(Sfx::Count)> last_{[] {
        std::array<double, static_cast<std::size_t>(Sfx::Count)> a{};
        a.fill(-1.0e9);
        return a;
    }()};
};

// Music crossfade and ducking as plain numbers, also tested without audio.
struct MusicMix {
    static constexpr float kFadeSeconds = 1.5f;
    float outGain = 0.0f;  // the track fading out
    float inGain = 0.0f;   // the track fading in (or playing)
    float duck = 1.0f;     // 1 = full, lower while a string snaps
    // Equal-power crossfade; `t` runs 0..1 over kFadeSeconds.
    static float fadeIn(float t);
    static float fadeOut(float t);
};

// Owns the audio device, every loaded sound and the music decks (RAII:
// the destructor unloads them and closes the device). Listens to the
// world's EventBus; menus call ui() directly.
//
// Two backends sit behind one interface (AudioSystem.cpp): raylib's mixer
// on desktop, and Web Audio nodes on the web, fed with samples decoded in
// WebAssembly. The web one opens only after the player's first click or
// key (unlock()), so the browser never logs an autoplay or deprecation
// warning, and it plays the same OGG files in every browser.
class AudioSystem {
public:
    AudioSystem(std::string dataRoot, const Settings& settings);
    ~AudioSystem();
    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    // Opens the device and loads the effects. Desktop calls this at once;
    // the web build calls it after the first user gesture.
    void unlock();
    bool ready() const { return ready_; }

    // Once per rendered frame: music streams, fades, ambience, volumes.
    void update(float dt);

    void play(Sfx cue, Vec2 at, float gain = 1.0f, float pitch = 1.0f);
    void ui(Sfx cue) { play(cue, listener_, 1.0f, 1.0f); }

    // The track to play (a staged asset path); "" fades to silence. A new
    // track crossfades over 1.5 s; asking for the current one does nothing.
    void setMusic(const std::string& track);
    // Music level multiplier this frame (string-cut hit-stop, slow motion).
    void setDuck(float amount) { duckTarget_ = amount; }
    // Muffles the music (pause menu, map), eased in and out.
    void setMuffled(bool muffled) { muffled_ = muffled; }
    // A short low-pass sweep on the music, for a string snapping.
    void dip(float seconds);
    // The camp fire's crackle, 0..1 by distance; eased toward each frame.
    void setAmbient(float level) { ambientTarget_ = level; }
    void setListener(Vec2 at) { listener_ = at; }

    // Subscribes to the world's events. Keep the returned subscriptions for
    // as long as the bus lives (WorldScene holds them).
    std::vector<Subscription> listen(EventBus& bus);

    // For the tests and the debug panel.
    const std::string& currentTrack() const { return wanted_; }
    int voicesPlaying() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::string root_;
    const Settings& settings_;
    bool ready_ = false;
    Vec2 listener_{};
    std::string wanted_;
    float duckTarget_ = 1.0f;
    bool muffled_ = false;
    float ambientTarget_ = 0.0f;
};

// Menus call this; a null system (tests) stays silent.
inline void uiSound(AudioSystem* audio, Sfx cue) {
    if (audio != nullptr) audio->ui(cue);
}

}  // namespace ss
