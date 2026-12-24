#pragma once

#include <algorithm>
#include <cstdint>

namespace ss {

// Accumulator for a fixed simulation rate. Rendering runs at the display
// rate and interpolates between the last two ticks with alpha().
class FixedClock {
public:
    static constexpr int kTickRate = 120;
    static constexpr double kStep = 1.0 / kTickRate;
    static constexpr double kMaxFrame = 0.25;  // avoid the spiral of death after a stall
    static constexpr int kMaxSteps = 8;

    int advance(double frameSeconds) {
        accumulator_ += std::clamp(frameSeconds, 0.0, kMaxFrame);
        int steps = 0;
        while (accumulator_ >= kStep && steps < kMaxSteps) {
            accumulator_ -= kStep;
            ++steps;
        }
        // Too far behind: drop the backlog rather than fast-forwarding.
        if (steps == kMaxSteps) accumulator_ = std::min(accumulator_, kStep * 0.999);
        ticks_ += static_cast<std::uint64_t>(steps);
        return steps;
    }

    float alpha() const { return static_cast<float>(accumulator_ / kStep); }
    std::uint64_t ticks() const { return ticks_; }

private:
    double accumulator_ = 0.0;
    std::uint64_t ticks_ = 0;
};

}  // namespace ss
