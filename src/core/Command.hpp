#pragma once

#include <array>
#include <cstdint>

namespace ss {

// What an actor is asked to do this tick. Players, AI and replays all
// produce the same commands, so actors never read devices directly.
struct Command {
    enum class Kind : std::uint8_t { Move, Look, Jump, ReleaseJump, Attack, Dash, Heal, Hover };
    Kind kind = Kind::Move;
    float value = 0.0f;  // Move/Look/Hover: axis in -1..1, Heal: 1 while held
};

class CommandList {
public:
    void push(Command c) {
        if (count_ < items_.size()) items_[count_++] = c;
    }
    const Command* begin() const { return items_.data(); }
    const Command* end() const { return items_.data() + count_; }
    std::size_t size() const { return count_; }

private:
    std::array<Command, 8> items_{};
    std::size_t count_ = 0;
};

}  // namespace ss
