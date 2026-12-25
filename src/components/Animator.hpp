#pragma once

#include <array>
#include <cstdint>

#include "core/Math.hpp"

struct Texture;
typedef struct Texture Texture2D;

namespace ss {

enum class AnimId : std::uint8_t { Idle, Run, Jump, Fall, Attack1, Attack2, Dash, Hurt, Death, Rest, Attack3, Count };

// One horizontal strip sheet. `pivot` is the feet point inside a frame,
// measured from the art when the sheet is imported.
struct AnimClip {
    const Texture2D* texture = nullptr;
    int frameW = 0;
    int frameH = 0;
    int frameCount = 0;
    int ticksPerFrame = 12;
    bool loop = true;
    Vec2 pivot{};
    // Frames where a foot strikes the ground (run cycles), -1 when unused.
    std::array<std::int8_t, 2> contactFrames{-1, -1};
};

// Shared per sprite set (Type Object): every goblin points at the same set.
struct AnimSet {
    std::array<AnimClip, static_cast<std::size_t>(AnimId::Count)> clips{};
    const AnimClip& operator[](AnimId id) const { return clips[static_cast<std::size_t>(id)]; }
    AnimClip& operator[](AnimId id) { return clips[static_cast<std::size_t>(id)]; }
};

// Plays clips one tick at a time. Attacks can be re-timed so that the
// wind-up, swing and recovery frames line up with the attack's frame data.
class Animator {
public:
    static constexpr int kMaxFrames = 24;

    void setSet(const AnimSet* set) { set_ = set; }
    const AnimSet* set() const { return set_; }

    void play(AnimId id, bool restart = false);
    void playSynced(AnimId id, int startupTicks, int activeTicks, int recoveryTicks, int windupFrames,
                    int swingFrames);
    void advance();

    AnimId current() const { return id_; }
    int frame() const { return frame_; }
    bool finished() const { return finished_; }
    const AnimClip* clip() const;
    Rect sourceRect() const;  // current frame inside the strip

    // Draws the current frame with its pivot on `feet`, mirrored when facing left.
    void draw(Vec2 feet, Facing facing, std::uint8_t alpha = 255) const;

private:
    void setUniform(int frames, int ticks);

    const AnimSet* set_ = nullptr;
    AnimId id_ = AnimId::Idle;
    int frame_ = 0;
    int tickInFrame_ = 0;
    bool finished_ = false;
    bool started_ = false;
    int frameCount_ = 0;
    bool loop_ = true;
    std::array<std::uint16_t, kMaxFrames> durations_{};
};

}  // namespace ss
