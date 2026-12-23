#include <doctest/doctest.h>

#include <cmath>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "TestWorld.hpp"
#include "audio/AudioSystem.hpp"
#include "data/SaveSystem.hpp"

using namespace ss;
using namespace ss::test;

TEST_CASE("a cue never sounds more voices than its cap") {
    VoiceGate gate;
    const CueSpec& slash = cueSpec(Sfx::Slash);
    CHECK(gate.allow(Sfx::Slash, 0.0, 0));
    CHECK_FALSE(gate.allow(Sfx::Slash, 0.0, slash.voices));
}

TEST_CASE("a cue repeated inside its gap is dropped, after it plays again") {
    VoiceGate gate;
    const CueSpec& step = cueSpec(Sfx::Step);
    REQUIRE(step.minGapMs > 0);
    gate.started(Sfx::Step, 1000.0);
    CHECK_FALSE(gate.allow(Sfx::Step, 1000.0 + step.minGapMs - 1, 0));
    CHECK(gate.allow(Sfx::Step, 1000.0 + step.minGapMs, 0));
    // Other cues keep their own clock.
    CHECK(gate.allow(Sfx::Jump, 1000.0, 0));
}

TEST_CASE("every cue names at least one recorded file") {
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        const CueSpec& spec = cueSpec(static_cast<Sfx>(i));
        CHECK(spec.files[0] != nullptr);
        CHECK(spec.voices >= 1);
    }
}

TEST_CASE("the music crossfade keeps equal power and ends on the new track") {
    for (float t = 0.0f; t <= 1.0f; t += 0.125f) {
        float a = MusicMix::fadeIn(t), b = MusicMix::fadeOut(t);
        CHECK(a * a + b * b == doctest::Approx(1.0f).epsilon(0.001));
    }
    CHECK(MusicMix::fadeIn(0.0f) == doctest::Approx(0.0f));
    CHECK(MusicMix::fadeIn(1.0f) == doctest::Approx(1.0f));
    CHECK(MusicMix::fadeOut(1.0f) == doctest::Approx(0.0f));
    CHECK(MusicMix::kFadeSeconds == doctest::Approx(1.5f));
}

TEST_CASE("the three volume levels survive the settings file") {
    Settings s;
    s.masterVolume = 0.6f;
    s.musicVolume = 0.3f;
    s.sfxVolume = 1.0f;
    Settings back;
    decodeSettings(encodeSettings(s), back);
    CHECK(back.masterVolume == doctest::Approx(0.6f));
    CHECK(back.musicVolume == doctest::Approx(0.3f));
    CHECK(back.sfxVolume == doctest::Approx(1.0f));
}

TEST_CASE("a settings file from before the mixer keeps its one level as master") {
    std::string old = "reduced_motion=0\nshake=100\nvolume=40\n";
    Settings s;
    decodeSettings(Bytes(old.begin(), old.end()), s);
    CHECK(s.masterVolume == doctest::Approx(0.4f));
    CHECK(s.musicVolume == doctest::Approx(Settings{}.musicVolume));
}

namespace {

// The hero's run strip as SpriteLibrary sets it up, without the texture.
AnimSet heroRunOnly() {
    AnimSet set;
    for (AnimClip& c : set.clips) c.frameCount = 4;
    set[AnimId::Run].frameCount = 8;
    set[AnimId::Run].ticksPerFrame = 9;  // 13 fps at 120 Hz
    set[AnimId::Run].contactFrames = {3, 7};
    return set;
}

}  // namespace

TEST_CASE("footsteps fall on the run cycle's contact frames, one per foot") {
    World w;
    AnimSet set = heroRunOnly();
    w.hero().animator.setSet(&set);
    w.settle();
    std::vector<int> frames;
    std::vector<int> ticks;
    int tick = 0;
    Subscription sub = w.sim->bus().subscribe(EventKind::PlayerMoved, [&](const GameEvent& e) {
        const auto& m = std::get<PlayerMoved>(e);
        if (m.kind != PlayerMoved::Kind::Step) return;
        frames.push_back(w.hero().animator.frame());
        ticks.push_back(tick);
    });
    InputFrame run;
    run.moveX = 1.0f;
    for (tick = 0; tick < 120; ++tick) w.step(run);
    // About a second of running: a handful of steps, never a burst.
    CHECK(frames.size() >= 3);
    CHECK(frames.size() <= 12);
    for (int f : frames) CHECK((f == 3 || f == 7));
    for (std::size_t i = 1; i < ticks.size(); ++i) CHECK(ticks[i] - ticks[i - 1] >= 8);
}

TEST_CASE("standing still makes no footsteps") {
    World w;
    AnimSet set = heroRunOnly();
    w.hero().animator.setSet(&set);
    w.settle();
    int steps = 0;
    Subscription sub = w.sim->bus().subscribe(EventKind::PlayerMoved, [&](const GameEvent& e) {
        if (std::get<PlayerMoved>(e).kind == PlayerMoved::Kind::Step) ++steps;
    });
    w.step({}, 120);
    CHECK(steps == 0);
}

TEST_CASE("every area and boss track is shipped as a streamed file") {
    std::ifstream in(std::string(SHADOW_CONTENT_DIR) + "gamedata.txt");
    REQUIRE(in);
    std::set<std::string> streamed;
    std::string line;
    while (std::getline(in, line))
        if (line.rfind("stream ", 0) == 0) streamed.insert(line.substr(7));
    int tracks = 0;
    for (const auto& [id, area] : content().areas())
        if (!area.musicTrack.empty()) {
            CHECK(streamed.contains(area.musicTrack));
            ++tracks;
        }
    for (const auto& [id, boss] : content().bosses())
        if (!boss.musicTrack.empty()) {
            CHECK(streamed.contains(boss.musicTrack));
            ++tracks;
        }
    CHECK(tracks == 3);
}
