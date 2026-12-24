#include "audio/AudioSystem.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
#include <cmath>
#include <numbers>

#include "core/Settings.hpp"
#include "raylib.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
// raylib compiles stb_vorbis into raudio.c with external linkage; only the
// declarations are needed here to stream music a chunk at a time.
#define STB_VORBIS_HEADER_ONLY
#include "external/stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY
#endif

namespace ss {
namespace {

constexpr std::size_t kCueCount = static_cast<std::size_t>(Sfx::Count);

// The mix. Gains were set by ear against the forest track at 70% music;
// voice caps and gaps keep a flurry of hits from turning into a buzz.
const std::array<CueSpec, kCueCount> kCues{{
    /* Slash        */ {{"sfx_slash_1", "sfx_slash_2", "sfx_slash_3"}, 0.55f, 0.06f, 2, 60},
    /* HitFlesh     */ {{"sfx_hit_flesh_1", "sfx_hit_flesh_2", "sfx_hit_flesh_3"}, 0.85f, 0.05f, 3, 40},
    /* HitArmor     */ {{"sfx_hit_armor_1", "sfx_hit_armor_2", nullptr}, 0.55f, 0.05f, 2, 50},
    /* EnemyDeath   */ {{"sfx_enemy_death_1", "sfx_enemy_death_2", nullptr}, 0.8f, 0.04f, 2, 80},
    /* PlayerHurt   */ {{"sfx_player_hurt", nullptr, nullptr}, 0.9f, 0.03f, 1, 150},
    /* Jump         */ {{"sfx_jump", nullptr, nullptr}, 0.45f, 0.08f, 1, 80},
    /* Land         */ {{"sfx_land", nullptr, nullptr}, 0.6f, 0.05f, 1, 120},
    /* Dash         */ {{"sfx_dash", nullptr, nullptr}, 0.6f, 0.04f, 1, 120},
    /* Step         */ {{"sfx_step_1", "sfx_step_2", nullptr}, 0.32f, 0.07f, 2, 90},
    /* Heal         */ {{"sfx_heal", nullptr, nullptr}, 0.55f, 0.0f, 1, 200},
    /* Pickup       */ {{"sfx_pickup", nullptr, nullptr}, 0.7f, 0.03f, 1, 120},
    /* Coin         */ {{"sfx_coin", "sfx_coin_2", nullptr}, 0.55f, 0.06f, 2, 70},
    /* DoorOpen     */ {{"sfx_door_open", nullptr, nullptr}, 0.7f, 0.0f, 1, 300},
    /* DoorClose    */ {{"sfx_door_close", nullptr, nullptr}, 0.75f, 0.0f, 1, 300},
    /* DoorSeal     */ {{"sfx_door_seal", nullptr, nullptr}, 0.7f, 0.0f, 1, 300},
    /* CampfireLight*/ {{"sfx_campfire_light", nullptr, nullptr}, 0.8f, 0.0f, 1, 500},
    /* StringSnap   */ {{"sfx_string_snap_1", "sfx_string_snap_2", nullptr}, 0.9f, 0.0f, 2, 100},
    /* StringStrain */ {{"sfx_string_strain", nullptr, nullptr}, 0.75f, 0.06f, 1, 400},
    /* BossImpact   */ {{"sfx_boss_impact_1", "sfx_boss_impact_2", nullptr}, 0.75f, 0.04f, 2, 90},
    /* UiMove       */ {{"sfx_ui_move", nullptr, nullptr}, 0.35f, 0.0f, 2, 40},
    /* UiConfirm    */ {{"sfx_ui_confirm", nullptr, nullptr}, 0.45f, 0.0f, 1, 80},
    /* UiBack       */ {{"sfx_ui_back", nullptr, nullptr}, 0.4f, 0.0f, 1, 80},
    /* UiOpen       */ {{"sfx_ui_open", nullptr, nullptr}, 0.4f, 0.0f, 1, 120},
    /* UiClose      */ {{"sfx_ui_close", nullptr, nullptr}, 0.4f, 0.0f, 1, 120},
    /* UiError      */ {{"sfx_ui_error", nullptr, nullptr}, 0.45f, 0.0f, 1, 200},
    /* UiPage       */ {{"sfx_ui_page", nullptr, nullptr}, 0.5f, 0.04f, 1, 150},
}};

}  // namespace

const CueSpec& cueSpec(Sfx cue) { return kCues[static_cast<std::size_t>(cue)]; }

bool VoiceGate::allow(Sfx cue, double nowMs, int playing) const {
    const CueSpec& spec = cueSpec(cue);
    if (playing >= spec.voices) return false;
    return nowMs - last_[static_cast<std::size_t>(cue)] >= static_cast<double>(spec.minGapMs);
}

float MusicMix::fadeIn(float t) { return std::sin(std::clamp(t, 0.0f, 1.0f) * std::numbers::pi_v<float> * 0.5f); }
float MusicMix::fadeOut(float t) { return std::cos(std::clamp(t, 0.0f, 1.0f) * std::numbers::pi_v<float> * 0.5f); }

namespace {

// What the mixer must offer. Voice counting, variants, fades and ducking
// live above it in AudioSystem, so both backends behave the same.
class Backend {
public:
    virtual ~Backend() = default;
    virtual bool open() = 0;
    // Loads one recorded variant; returns its handle (or -1) and length.
    virtual int loadSound(const std::string& path, int voices, double& seconds) = 0;
    virtual void playSound(int handle, float gain, float pitch, float pan) = 0;
    virtual bool deckLoad(int deck, const std::string& path) = 0;
    virtual void deckUnload(int deck) = 0;
    virtual bool deckLoaded(int deck) const = 0;
    virtual void deckGain(int deck, float gain) = 0;  // fade share, 0..1
    virtual void ambientLoad(const std::string& path) = 0;
    virtual void ambientGain(float gain) = 0;
    // Bus levels: everything, music (after ducking), effects; the music low-pass cut-off.
    virtual void levels(float master, float music, float sfx, float cutoffHz) = 0;
    virtual void pump() = 0;  // refill streams; once per frame
};

#if !defined(__EMSCRIPTEN__)

// ---- Desktop: raylib's miniaudio mixer --------------------------------------

// The music low-pass runs on the audio thread: one-pole filter per deck.
// The main thread writes the coefficient; the callback only reads it.
constexpr float kSampleRate = 48000.0f;
std::array<std::atomic<float>, 2> g_lpCoef{1.0f, 1.0f};
std::array<std::array<float, 2>, 2> g_lpState{};

float coefFor(float cutoffHz) {
    if (cutoffHz >= 18000.0f) return 1.0f;
    return 1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * cutoffHz / kSampleRate);
}

template <int Deck>
void lowPass(void* buffer, unsigned int frames) {
    float a = g_lpCoef[Deck].load(std::memory_order_relaxed);
    auto* s = static_cast<float*>(buffer);
    auto& st = g_lpState[Deck];
    if (a >= 1.0f) {
        // Keep the state on the signal so closing the filter never clicks.
        if (frames > 0) st = {s[2 * (frames - 1)], s[2 * (frames - 1) + 1]};
        return;
    }
    for (unsigned int i = 0; i < frames; ++i) {
        st[0] += a * (s[2 * i] - st[0]);
        st[1] += a * (s[2 * i + 1] - st[1]);
        s[2 * i] = st[0];
        s[2 * i + 1] = st[1];
    }
}

class RaylibBackend final : public Backend {
public:
    ~RaylibBackend() override {
        if (!open_) return;
        for (int i = 0; i < 2; ++i) deckUnload(i);
        if (ambientLoaded_) UnloadMusicStream(ambient_);
        for (Clip& c : clips_) {
            for (std::size_t k = 1; k < c.voices.size(); ++k) UnloadSoundAlias(c.voices[k]);
            UnloadSound(c.voices[0]);
        }
        CloseAudioDevice();
    }
    bool open() override {
        InitAudioDevice();
        open_ = IsAudioDeviceReady();
        return open_;
    }
    int loadSound(const std::string& path, int voices, double& seconds) override {
        Sound base = LoadSound(path.c_str());
        if (!IsSoundValid(base)) return -1;
        Clip c;
        c.voices.push_back(base);
        // Aliases share the decoded samples, so extra voices cost no memory.
        for (int k = 1; k < voices; ++k) c.voices.push_back(LoadSoundAlias(base));
        seconds = static_cast<double>(base.frameCount) / static_cast<double>(std::max(1u, base.stream.sampleRate));
        clips_.push_back(std::move(c));
        return static_cast<int>(clips_.size()) - 1;
    }
    void playSound(int handle, float gain, float pitch, float pan) override {
        Clip& c = clips_[static_cast<std::size_t>(handle)];
        Sound& s = c.voices[c.next];
        c.next = (c.next + 1) % c.voices.size();
        SetSoundVolume(s, std::clamp(gain * sfx_, 0.0f, 1.0f));
        SetSoundPitch(s, pitch);
        SetSoundPan(s, 0.5f - pan * 0.5f);  // raylib 5.5: 0.5 is centre, 1 is left
        PlaySound(s);
    }
    bool deckLoad(int i, const std::string& path) override {
        deckUnload(i);
        Deck& d = decks_[static_cast<std::size_t>(i)];
        d.music = LoadMusicStream(path.c_str());
        if (!IsMusicValid(d.music)) return false;
        d.music.looping = true;
        d.loaded = true;
        if (i == 0) AttachAudioStreamProcessor(d.music.stream, lowPass<0>);
        else AttachAudioStreamProcessor(d.music.stream, lowPass<1>);
        SetMusicVolume(d.music, 0.0f);
        PlayMusicStream(d.music);
        return true;
    }
    void deckUnload(int i) override {
        Deck& d = decks_[static_cast<std::size_t>(i)];
        if (!d.loaded) return;
        StopMusicStream(d.music);
        if (i == 0) DetachAudioStreamProcessor(d.music.stream, lowPass<0>);
        else DetachAudioStreamProcessor(d.music.stream, lowPass<1>);
        UnloadMusicStream(d.music);
        d = Deck{};
    }
    bool deckLoaded(int i) const override { return decks_[static_cast<std::size_t>(i)].loaded; }
    void deckGain(int i, float g) override { decks_[static_cast<std::size_t>(i)].gain = g; }
    void ambientLoad(const std::string& path) override {
        ambient_ = LoadMusicStream(path.c_str());
        if (!IsMusicValid(ambient_)) return;
        ambient_.looping = true;
        ambientLoaded_ = true;
        SetMusicVolume(ambient_, 0.0f);
        PlayMusicStream(ambient_);
    }
    void ambientGain(float g) override { ambientGain_ = g; }
    void levels(float master, float music, float sfx, float cutoffHz) override {
        SetMasterVolume(master);
        music_ = music;
        sfx_ = sfx;
        float coef = coefFor(cutoffHz);
        g_lpCoef[0].store(coef, std::memory_order_relaxed);
        g_lpCoef[1].store(coef, std::memory_order_relaxed);
    }
    void pump() override {
        for (Deck& d : decks_) {
            if (!d.loaded) continue;
            SetMusicVolume(d.music, std::clamp(d.gain * music_, 0.0f, 1.0f));
            UpdateMusicStream(d.music);
        }
        if (ambientLoaded_) {
            SetMusicVolume(ambient_, std::clamp(ambientGain_ * sfx_, 0.0f, 1.0f));
            UpdateMusicStream(ambient_);
        }
    }

private:
    struct Clip {
        std::vector<Sound> voices;
        std::size_t next = 0;
    };
    struct Deck {
        Music music{};
        bool loaded = false;
        float gain = 0.0f;
    };
    bool open_ = false;
    std::vector<Clip> clips_;
    std::array<Deck, 2> decks_{};
    Music ambient_{};
    bool ambientLoaded_ = false;
    float ambientGain_ = 0.0f;
    float music_ = 1.0f;
    float sfx_ = 1.0f;
};

using PlatformBackend = RaylibBackend;

#else

// ---- Web: Web Audio nodes, samples decoded in WebAssembly --------------------
// The miniaudio backend on the web drives a ScriptProcessorNode, which
// browsers flag as deprecated in the console. Instead, every effect is
// decoded once (raylib's LoadWave, stb_vorbis) into an AudioBuffer, and
// music is decoded a chunk at a time and scheduled gaplessly on
// AudioBufferSourceNodes. Routing: decks -> low-pass -> music bus;
// effects -> panner -> effects bus; both -> master -> speakers.

// clang-format off
EM_JS(int, ss_audio_open, (), {
    var Ctx = window.AudioContext || window.webkitAudioContext;
    if (!Ctx) return 0;
    // The page creates the context inside the first gesture (web/shell.html).
    var ctx = Module.ssAudioCtx || new Ctx();
    Module.ssAudioCtx = ctx;
    if (ctx.state === 'suspended') ctx.resume();
    var a = { ctx: ctx, buffers: [], decks: [], ambient: null };
    a.master = ctx.createGain();
    a.master.connect(ctx.destination);
    a.sfx = ctx.createGain();
    a.sfx.connect(a.master);
    a.music = ctx.createGain();
    a.music.connect(a.master);
    a.filter = ctx.createBiquadFilter();
    a.filter.type = 'lowpass';
    a.filter.frequency.value = 20000;
    a.filter.Q.value = 0.5;
    a.filter.connect(a.music);
    for (var i = 0; i < 2; i++) {
        var g = ctx.createGain();
        g.gain.value = 0;
        g.connect(a.filter);
        a.decks.push({ gain: g, sources: [] });
    }
    Module.ssAudio = a;
    return 1;
});

EM_JS(int, ss_audio_buffer, (const float* data, int frames, int channels, int rate), {
    var a = Module.ssAudio;
    var buf = a.ctx.createBuffer(channels, frames, rate);
    for (var c = 0; c < channels; c++) {
        var out = buf.getChannelData(c);
        var base = data >> 2;
        for (var i = 0; i < frames; i++) out[i] = HEAPF32[base + i * channels + c];
    }
    a.buffers.push(buf);
    return a.buffers.length - 1;
});

EM_JS(void, ss_audio_play, (int id, float gain, float rate, float pan), {
    var a = Module.ssAudio;
    var src = a.ctx.createBufferSource();
    src.buffer = a.buffers[id];
    src.playbackRate.value = rate;
    var g = a.ctx.createGain();
    g.gain.value = gain;
    src.connect(g);
    if (a.ctx.createStereoPanner) {
        var p = a.ctx.createStereoPanner();
        p.pan.value = pan;
        g.connect(p);
        p.connect(a.sfx);
    } else {
        g.connect(a.sfx);
    }
    src.start();
});

EM_JS(double, ss_audio_time, (), { return Module.ssAudio.ctx.currentTime; });

EM_JS(void, ss_audio_schedule, (int deck, const float* data, int frames, int channels, int rate, double when), {
    var a = Module.ssAudio;
    var d = a.decks[deck];
    var buf = a.ctx.createBuffer(channels, frames, rate);
    var base = data >> 2;
    for (var c = 0; c < channels; c++) {
        var out = buf.getChannelData(c);
        for (var i = 0; i < frames; i++) out[i] = HEAPF32[base + i * channels + c];
    }
    var src = a.ctx.createBufferSource();
    src.buffer = buf;
    src.connect(d.gain);
    src.start(when);
    d.sources.push(src);
    src.onended = function () {
        var k = d.sources.indexOf(src);
        if (k >= 0) d.sources.splice(k, 1);
    };
});

EM_JS(void, ss_audio_deck_stop, (int deck), {
    var d = Module.ssAudio.decks[deck];
    d.sources.forEach(function (s) { try { s.stop(); } catch (e) {} });
    d.sources = [];
    d.gain.gain.value = 0;
});

EM_JS(void, ss_audio_deck_gain, (int deck, float gain), {
    var a = Module.ssAudio;
    a.decks[deck].gain.gain.setTargetAtTime(gain, a.ctx.currentTime, 0.02);
});

EM_JS(void, ss_audio_ambient, (int id, float gain), {
    var a = Module.ssAudio;
    if (!a.ambient) {
        var src = a.ctx.createBufferSource();
        src.buffer = a.buffers[id];
        src.loop = true;
        var g = a.ctx.createGain();
        g.gain.value = 0;
        src.connect(g);
        g.connect(a.sfx);
        src.start();
        a.ambient = g;
    }
    a.ambient.gain.setTargetAtTime(gain, a.ctx.currentTime, 0.05);
});

EM_JS(void, ss_audio_levels, (float master, float music, float sfx, float cutoff), {
    var a = Module.ssAudio;
    var t = a.ctx.currentTime;
    a.master.gain.setTargetAtTime(master, t, 0.02);
    a.music.gain.setTargetAtTime(music, t, 0.03);
    a.sfx.gain.setTargetAtTime(sfx, t, 0.02);
    a.filter.frequency.setTargetAtTime(cutoff, t, 0.03);
});
// clang-format on

class WebBackend final : public Backend {
public:
    ~WebBackend() override {
        for (int i = 0; i < 2; ++i) deckUnload(i);
    }
    bool open() override { return ss_audio_open() != 0; }
    int loadSound(const std::string& path, int, double& seconds) override {
        Wave w = LoadWave(path.c_str());
        if (!IsWaveValid(w)) return -1;
        WaveFormat(&w, static_cast<int>(w.sampleRate), 32, static_cast<int>(w.channels));
        int id = ss_audio_buffer(static_cast<const float*>(w.data), static_cast<int>(w.frameCount), static_cast<int>(w.channels),
                                 static_cast<int>(w.sampleRate));
        seconds = static_cast<double>(w.frameCount) / static_cast<double>(std::max(1u, w.sampleRate));
        UnloadWave(w);
        return id;
    }
    void playSound(int handle, float gain, float pitch, float pan) override { ss_audio_play(handle, gain, pitch, pan); }
    bool deckLoad(int i, const std::string& path) override {
        deckUnload(i);
        Deck& d = decks_[static_cast<std::size_t>(i)];
        int bytes = 0;
        d.file = LoadFileData(path.c_str(), &bytes);
        if (d.file == nullptr) return false;
        d.vorbis = stb_vorbis_open_memory(d.file, bytes, nullptr, nullptr);
        if (d.vorbis == nullptr) {
            UnloadFileData(d.file);
            d.file = nullptr;
            return false;
        }
        stb_vorbis_info info = stb_vorbis_get_info(d.vorbis);
        d.channels = std::clamp(info.channels, 1, 2);
        d.rate = static_cast<int>(info.sample_rate);
        // Start a moment ahead so the first chunk is never late.
        d.until = ss_audio_time() + 0.05;
        d.loaded = true;
        return true;
    }
    void deckUnload(int i) override {
        Deck& d = decks_[static_cast<std::size_t>(i)];
        if (!d.loaded) return;
        ss_audio_deck_stop(i);
        stb_vorbis_close(d.vorbis);
        UnloadFileData(d.file);
        d = Deck{};
    }
    bool deckLoaded(int i) const override { return decks_[static_cast<std::size_t>(i)].loaded; }
    void deckGain(int i, float g) override {
        Deck& d = decks_[static_cast<std::size_t>(i)];
        if (std::fabs(d.gain - g) < 0.002f) return;
        d.gain = g;
        ss_audio_deck_gain(i, g);
    }
    void ambientLoad(const std::string& path) override {
        double seconds = 0.0;
        ambient_ = loadSound(path, 1, seconds);
    }
    void ambientGain(float g) override {
        if (ambient_ < 0 || std::fabs(g - ambientLast_) < 0.005f) return;
        ambientLast_ = g;
        ss_audio_ambient(ambient_, g);
    }
    void levels(float master, float music, float sfx, float cutoffHz) override {
        std::array<float, 4> now{master, music, sfx, cutoffHz};
        bool changed = false;
        for (std::size_t k = 0; k < now.size(); ++k) changed = changed || std::fabs(now[k] - last_[k]) > (k == 3 ? 5.0f : 0.002f);
        if (!changed) return;
        last_ = now;
        ss_audio_levels(master, music, sfx, std::min(cutoffHz, 20000.0f));
    }
    void pump() override {
        double now = ss_audio_time();
        for (int i = 0; i < 2; ++i) {
            Deck& d = decks_[static_cast<std::size_t>(i)];
            if (!d.loaded) continue;
            // A frame that ran late (a room load) must not leave a gap: if the
            // schedule fell behind, restart it just ahead of now.
            if (d.until < now) d.until = now + 0.03;
            // Keep about 0.75 s queued; each chunk is about 0.19 s.
            int guard = 0;
            while (d.until - now < kLookahead && guard++ < 8) {
                int got = stb_vorbis_get_samples_float_interleaved(d.vorbis, d.channels, chunk_.data(), kChunkFrames * d.channels);
                if (got <= 0) {
                    stb_vorbis_seek_start(d.vorbis);  // loop the track
                    continue;
                }
                ss_audio_schedule(i, chunk_.data(), got, d.channels, d.rate, d.until);
                d.until += static_cast<double>(got) / static_cast<double>(d.rate);
            }
        }
    }

private:
    static constexpr int kChunkFrames = 8192;
    static constexpr double kLookahead = 0.75;
    struct Deck {
        unsigned char* file = nullptr;
        stb_vorbis* vorbis = nullptr;
        int channels = 2;
        int rate = 44100;
        double until = 0.0;
        float gain = -1.0f;
        bool loaded = false;
    };
    std::array<Deck, 2> decks_{};
    std::array<float, kChunkFrames * 2> chunk_{};
    int ambient_ = -1;
    float ambientLast_ = -1.0f;
    std::array<float, 4> last_{-1.0f, -1.0f, -1.0f, -1.0f};
};

using PlatformBackend = WebBackend;

#endif

}  // namespace

// ---- AudioSystem --------------------------------------------------------------

struct AudioSystem::Impl {
    struct Variant {
        int handle = -1;
        double seconds = 0.0;
    };
    struct Cue {
        std::array<Variant, 3> variants;
        int count = 0;
        int last = -1;
        std::vector<double> endsAt;  // when each sounding voice finishes, ms
    };

    PlatformBackend backend;
    std::array<Cue, kCueCount> cues;
    VoiceGate gate;
    int active = 0;      // deck fading in or playing
    float fadeT = 1.0f;  // 0..1 through the current crossfade
    std::string pending;  // wanted but not yet on disk (web streaming)
    bool pendingSilence = false;
    float ambientLevel = 0.0f;
    float duck = 1.0f;
    float muffle = 0.0f;  // 0 open, 1 muffled
    float dipLeft = 0.0f;
    float dipLength = 0.0f;
    std::uint32_t seed = 0x9E3779B9u;

    float random01() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return static_cast<float>(seed & 0xFFFFFFu) / static_cast<float>(0x1000000);
    }
    int sounding(Cue& c, double now) {
        std::erase_if(c.endsAt, [now](double t) { return t <= now; });
        return static_cast<int>(c.endsAt.size());
    }
};

AudioSystem::AudioSystem(std::string dataRoot, const Settings& settings)
    : impl_(std::make_unique<Impl>()), root_(std::move(dataRoot)), settings_(settings) {}

AudioSystem::~AudioSystem() = default;

void AudioSystem::unlock() {
    if (ready_) return;
    if (!impl_->backend.open()) return;
    ready_ = true;
    for (std::size_t i = 0; i < kCueCount; ++i) {
        const CueSpec& spec = kCues[i];
        Impl::Cue& cue = impl_->cues[i];
        for (const char* name : spec.files) {
            if (name == nullptr) break;
            std::string path = root_ + "assets/sfx/" + name + ".ogg";
            if (!FileExists(path.c_str())) continue;
            Impl::Variant& v = cue.variants[static_cast<std::size_t>(cue.count)];
            v.handle = impl_->backend.loadSound(path, spec.voices, v.seconds);
            if (v.handle >= 0) ++cue.count;
        }
    }
    std::string fire = root_ + "assets/sfx/sfx_campfire_loop.ogg";
    if (FileExists(fire.c_str())) impl_->backend.ambientLoad(fire);
    // A track asked for before the device opened starts now.
    if (!wanted_.empty()) impl_->pending = wanted_;
}

int AudioSystem::voicesPlaying() const {
    if (!ready_) return 0;
    double now = GetTime() * 1000.0;
    int n = 0;
    for (Impl::Cue& c : impl_->cues) n += impl_->sounding(c, now);
    return n;
}

void AudioSystem::play(Sfx id, Vec2 at, float gain, float pitch) {
    if (!ready_) return;
    Impl::Cue& cue = impl_->cues[static_cast<std::size_t>(id)];
    if (cue.count == 0) return;
    const CueSpec& spec = kCues[static_cast<std::size_t>(id)];
    double now = GetTime() * 1000.0;
    if (!impl_->gate.allow(id, now, impl_->sounding(cue, now))) return;
    // A different variant from last time when there is a choice.
    int pick = static_cast<int>(impl_->random01() * static_cast<float>(cue.count)) % cue.count;
    if (cue.count > 1 && pick == cue.last) pick = (pick + 1) % cue.count;
    const Impl::Variant& v = cue.variants[static_cast<std::size_t>(pick)];
    // Distance from the camera centre sets the level; the side, a gentle pan.
    Vec2 d = at - listener_;
    float dist = std::sqrt(d.x * d.x + d.y * d.y);
    float near = std::clamp(1.15f - dist / 420.0f, 0.3f, 1.0f);
    float pan = std::clamp(d.x / 240.0f, -1.0f, 1.0f) * 0.35f;
    float rate = pitch * (1.0f + (impl_->random01() * 2.0f - 1.0f) * spec.pitchJitter);
    impl_->backend.playSound(v.handle, spec.gain * gain * near, rate, pan);
    impl_->gate.started(id, now);
    cue.endsAt.push_back(now + v.seconds * 1000.0 / static_cast<double>(std::max(0.25f, rate)));
    cue.last = pick;
}

void AudioSystem::setMusic(const std::string& track) {
    if (track == wanted_) return;
    wanted_ = track;
    if (!ready_) return;
    impl_->pending = track;
    impl_->pendingSilence = track.empty();
}

void AudioSystem::dip(float seconds) {
    impl_->dipLength = seconds;
    impl_->dipLeft = seconds;
}

void AudioSystem::update(float dt) {
    if (!ready_) return;
    Impl& m = *impl_;
    Backend& b = m.backend;
    dt = std::min(dt, 0.1f);

    // Start a pending track once its file exists (the web fetches music
    // after the first frame); the playing deck becomes the fading one.
    if (m.pendingSilence) {
        m.pendingSilence = false;
        int next = 1 - m.active;
        b.deckUnload(next);
        m.active = next;
        m.fadeT = 0.0f;
    } else if (!m.pending.empty()) {
        std::string full = root_ + m.pending;
        int next = 1 - m.active;
        if (FileExists(full.c_str()) && b.deckLoad(next, full)) {
            m.active = next;
            m.fadeT = 0.0f;
            m.pending.clear();
        }
    }
    m.fadeT = std::min(1.0f, m.fadeT + dt / MusicMix::kFadeSeconds);
    if (m.fadeT >= 1.0f) b.deckUnload(1 - m.active);
    b.deckGain(m.active, MusicMix::fadeIn(m.fadeT));
    b.deckGain(1 - m.active, MusicMix::fadeOut(m.fadeT));

    // Ducking eases down fast and recovers slower, so a snap reads as a hush.
    float rate = duckTarget_ < m.duck ? 8.0f : 2.5f;
    m.duck += (duckTarget_ - m.duck) * std::min(1.0f, rate * dt);
    m.muffle += ((muffled_ ? 1.0f : 0.0f) - m.muffle) * std::min(1.0f, 6.0f * dt);
    float cutoff = 20000.0f;
    if (m.muffle > 0.01f) cutoff = std::min(cutoff, 20000.0f * std::pow(900.0f / 20000.0f, m.muffle));
    if (m.dipLeft > 0.0f) {
        // Drop to 380 Hz, then sweep back open over the dip.
        float t = 1.0f - m.dipLeft / std::max(0.01f, m.dipLength);
        cutoff = std::min(cutoff, 380.0f * std::pow(20000.0f / 380.0f, t * t));
        m.dipLeft -= dt;
    }
    m.ambientLevel += (ambientTarget_ - m.ambientLevel) * std::min(1.0f, 3.0f * dt);
    b.ambientGain(m.ambientLevel);
    b.levels(settings_.masterVolume, settings_.musicVolume * m.duck, settings_.sfxVolume, cutoff);
    b.pump();
}

std::vector<Subscription> AudioSystem::listen(EventBus& bus) {
    std::vector<Subscription> subs;
    subs.push_back(bus.subscribe(EventKind::Hit, [this](const GameEvent& e) {
        const auto& hit = std::get<HitEvent>(e);
        if (hit.attacker == hit.target) {
            // A boss's own blow landing on the floor (slams, snaps, the fall).
            play(Sfx::BossImpact, hit.point, std::clamp(0.5f + hit.trauma, 0.5f, 1.0f));
        } else if (hit.targetIsPlayer) {
            play(Sfx::PlayerHurt, hit.point, 1.0f, hit.killed ? 0.8f : 1.0f);
        } else {
            play(hit.armored ? Sfx::HitArmor : Sfx::HitFlesh, hit.point, hit.killed ? 1.0f : 0.85f);
            // Armour still gives a little flesh under the clang.
            if (hit.armored) play(Sfx::HitFlesh, hit.point, 0.45f, 0.9f);
        }
    }));
    subs.push_back(bus.subscribe(EventKind::Death, [this](const GameEvent& e) {
        const auto& d = std::get<DeathEvent>(e);
        if (!d.isPlayer) play(Sfx::EnemyDeath, d.at);
    }));
    subs.push_back(bus.subscribe(EventKind::PlayerHealed, [this](const GameEvent&) { play(Sfx::Heal, listener_); }));
    subs.push_back(bus.subscribe(EventKind::PickupCollected, [this](const GameEvent& e) {
        const auto& p = std::get<PickupCollected>(e);
        play(p.charm ? Sfx::Pickup : Sfx::Coin, p.at);
    }));
    subs.push_back(bus.subscribe(EventKind::ShadeRecovered, [this](const GameEvent& e) {
        const auto& s = std::get<ShadeRecovered>(e);
        play(Sfx::Coin, s.at);
        play(Sfx::Pickup, s.at, 0.8f, 0.9f);
    }));
    subs.push_back(bus.subscribe(EventKind::AbilityGranted, [this](const GameEvent&) {
        play(Sfx::Pickup, listener_, 1.0f, 0.85f);
        play(Sfx::Heal, listener_, 0.8f, 0.9f);
    }));
    // A string snaps: the twang, the boss's weight hitting the floor (sent as
    // its own Hit event), and the music dropping into a low-pass for a moment.
    subs.push_back(bus.subscribe(EventKind::BossPhaseChanged, [this](const GameEvent& e) {
        play(Sfx::StringSnap, std::get<BossPhaseChanged>(e).at);
        dip(0.9f);
    }));
    subs.push_back(bus.subscribe(EventKind::BossDefeated, [this](const GameEvent& e) {
        Vec2 at = std::get<BossDefeated>(e).at;
        play(Sfx::StringSnap, at, 1.0f, 0.75f);
        play(Sfx::StringSnap, at, 0.7f, 0.6f);
        dip(2.2f);
    }));
    subs.push_back(bus.subscribe(EventKind::PlayerMoved, [this](const GameEvent& e) {
        const auto& m = std::get<PlayerMoved>(e);
        switch (m.kind) {
            case PlayerMoved::Kind::Jump: play(Sfx::Jump, m.at); break;
            case PlayerMoved::Kind::Land: play(Sfx::Land, m.at, 0.45f + 0.55f * m.strength, 1.05f - 0.1f * m.strength); break;
            case PlayerMoved::Kind::Dash: play(Sfx::Dash, m.at); break;
            case PlayerMoved::Kind::Swing: play(Sfx::Slash, m.at); break;
            case PlayerMoved::Kind::Step: play(Sfx::Step, m.at); break;
        }
    }));
    subs.push_back(bus.subscribe(EventKind::WorldCue, [this](const GameEvent& e) {
        const auto& c = std::get<WorldCue>(e);
        switch (c.kind) {
            case WorldCue::Kind::GateSealed:
                play(Sfx::DoorClose, c.at);
                play(Sfx::DoorSeal, c.at, 0.9f, 0.85f);
                break;
            case WorldCue::Kind::GateOpened: play(Sfx::DoorOpen, c.at); break;
            case WorldCue::Kind::CampfireLit: play(Sfx::CampfireLight, c.at); break;
            case WorldCue::Kind::StringStrain: play(Sfx::StringStrain, c.at, 1.0f, 0.8f); break;
            case WorldCue::Kind::Purchase: play(Sfx::Coin, c.at); break;
            case WorldCue::Kind::Denied: play(Sfx::UiError, c.at); break;
        }
    }));
    return subs;
}

}  // namespace ss
