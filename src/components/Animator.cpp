#include "components/Animator.hpp"

#include <algorithm>

#include "raylib.h"

namespace ss {

const AnimClip* Animator::clip() const {
    if (set_ == nullptr) return nullptr;
    const AnimClip& c = (*set_)[id_];
    return c.frameCount > 0 ? &c : nullptr;
}

Rect Animator::sourceRect() const {
    const AnimClip* c = clip();
    if (c == nullptr) return {};
    auto fw = static_cast<float>(c->frameW);
    return {fw * static_cast<float>(std::min(frame_, c->frameCount - 1)), 0.0f, fw, static_cast<float>(c->frameH)};
}

void Animator::setUniform(int frames, int ticks) {
    frameCount_ = std::clamp(frames, 1, kMaxFrames);
    for (int i = 0; i < frameCount_; ++i) durations_[static_cast<std::size_t>(i)] = static_cast<std::uint16_t>(std::max(1, ticks));
}

void Animator::play(AnimId id, bool restart) {
    if (started_ && id == id_ && !restart) return;
    started_ = true;
    id_ = id;
    frame_ = 0;
    tickInFrame_ = 0;
    finished_ = false;
    const AnimClip* c = clip();
    loop_ = c ? c->loop : true;
    setUniform(c ? c->frameCount : 1, c ? c->ticksPerFrame : 12);
}

void Animator::playSynced(AnimId id, int startupTicks, int activeTicks, int recoveryTicks, int windupFrames,
                          int swingFrames) {
    play(id, true);
    loop_ = false;
    int frames = frameCount_;
    windupFrames = std::clamp(windupFrames, 1, frames);
    swingFrames = std::clamp(swingFrames, 1, std::max(1, frames - windupFrames));
    int recoverFrames = frames - windupFrames - swingFrames;
    // Spread each phase's ticks over its frames; leftovers go to the earliest frames.
    auto spread = [&](int first, int count, int ticks) {
        if (count <= 0) return;
        int base = ticks / count;
        int extra = ticks % count;
        for (int i = 0; i < count; ++i)
            durations_[static_cast<std::size_t>(first + i)] = static_cast<std::uint16_t>(std::max(1, base + (i < extra ? 1 : 0)));
    };
    spread(0, windupFrames, startupTicks);
    spread(windupFrames, swingFrames, activeTicks);
    if (recoverFrames > 0) {
        spread(windupFrames + swingFrames, recoverFrames, recoveryTicks);
    } else {
        durations_[static_cast<std::size_t>(frames - 1)] =
            static_cast<std::uint16_t>(durations_[static_cast<std::size_t>(frames - 1)] + recoveryTicks);
    }
}

void Animator::advance() {
    if (finished_) return;
    if (++tickInFrame_ < durations_[static_cast<std::size_t>(frame_)]) return;
    tickInFrame_ = 0;
    if (frame_ + 1 < frameCount_) {
        ++frame_;
    } else if (loop_) {
        frame_ = 0;
    } else {
        finished_ = true;
    }
}

void Animator::draw(Vec2 feet, Facing facing, std::uint8_t alpha) const {
    const AnimClip* c = clip();
    if (c == nullptr || c->texture == nullptr) return;
    auto fw = static_cast<float>(c->frameW);
    auto fh = static_cast<float>(c->frameH);
    Rectangle src{fw * static_cast<float>(std::min(frame_, c->frameCount - 1)), 0.0f, fw, fh};
    float pivotX = c->pivot.x;
    if (facing == Facing::Left) {
        src.width = -fw;
        pivotX = fw - c->pivot.x;
    }
    Vector2 at{roundPx(feet.x - pivotX), roundPx(feet.y - c->pivot.y)};
    DrawTextureRec(*c->texture, src, at, Color{255, 255, 255, alpha});
}

}  // namespace ss
