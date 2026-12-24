#pragma once

#include <string>
#include <vector>

#include "core/Input.hpp"

namespace ss {

// Plays a small text script of input instead of reading devices, for
// repeatable captures and soak runs on the desktop build:
//
//   # tick  command  [argument]
//   120 down right
//   200 tap attack
//   260 up right
//   300 shot boss-intro.png
//   900 quit
//
// Buttons: left right up down jump attack dash heal confirm dev. `tap`
// presses for one tick. Ticks count from the first simulated tick.
class ScriptedInput {
public:
    static ScriptedInput fromFile(const std::string& path);

    InputFrame sample(int tick);
    // Screenshot names due at this tick, removed once returned.
    std::vector<std::string> shotsDue(int tick);
    bool quitDue(int tick) const { return quitTick_ >= 0 && tick >= quitTick_; }

private:
    struct Step {
        int tick = 0;
        enum class Op { Down, Up, Tap, Shot } op = Op::Tap;
        std::string arg;
    };
    void set(const std::string& button, bool down, bool edge);

    std::vector<Step> steps_;
    std::size_t next_ = 0;
    std::vector<Step> shots_;
    InputFrame held_{};
    int quitTick_ = -1;
};

}  // namespace ss
