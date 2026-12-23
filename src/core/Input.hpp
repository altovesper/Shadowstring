#pragma once

#include <cstdint>

namespace ss {

// One tick of player input. Edges (pressed/released) are latched per frame
// and handed to exactly one tick, so a tap is never lost or doubled when a
// frame runs zero or several ticks.
struct InputFrame {
    float moveX = 0.0f;
    float moveY = 0.0f;
    bool jumpHeld = false;
    bool jumpPressed = false;
    bool jumpReleased = false;
    bool attackPressed = false;
    bool dashPressed = false;
    bool healHeld = false;
    bool confirmPressed = false;
    bool backPressed = false;
    bool devPressed = false;  // F6 with --dev: developer shortcut, never in normal play
};

enum class InputDevice : std::uint8_t { Keyboard, Gamepad };

class InputMapper {
public:
    void poll();           // once per rendered frame, reads devices
    InputFrame sample();   // once per tick, consumes latched edges
    InputDevice lastDevice() const { return lastDevice_; }

private:
    InputFrame held_{};
    bool jumpPressed_ = false;
    bool jumpReleased_ = false;
    bool attackPressed_ = false;
    bool dashPressed_ = false;
    bool confirmPressed_ = false;
    bool backPressed_ = false;
    bool devPressed_ = false;
    bool prevGamepadDash_ = false;
    InputDevice lastDevice_ = InputDevice::Keyboard;
};

}  // namespace ss
