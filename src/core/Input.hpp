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
    // Menu edges: a direction newly pushed this frame.
    bool upPressed = false;
    bool downPressed = false;
    bool leftPressed = false;
    bool rightPressed = false;
    bool pausePressed = false;   // Esc, P, Start
    bool mapPressed = false;     // Tab, M, Select
    bool deletePressed = false;  // Delete, gamepad Y (slot select only)
};

// On-screen buttons on touch devices (web). The page reports presses
// through ss_touch(); the mapper reads them like any other device.
enum class TouchButton : std::uint8_t { Left, Right, Up, Down, Jump, Attack, Dash, Heal, Pause, Map, Count };
void setTouchButton(TouchButton button, bool down);
// True while the on-screen buttons are the player's controls: the page is
// on a touch screen and no key has been pressed since the last tap. Hints
// then name the buttons ("Ketuk Lompat") instead of keys.
bool touchUi();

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
    bool upPressed_ = false;
    bool downPressed_ = false;
    bool leftPressed_ = false;
    bool rightPressed_ = false;
    bool pausePressed_ = false;
    bool mapPressed_ = false;
    bool deletePressed_ = false;
    float prevX_ = 0.0f;
    float prevY_ = 0.0f;
    bool prevTouch_[static_cast<int>(TouchButton::Count)] = {};
    bool prevGamepadDash_ = false;
    InputDevice lastDevice_ = InputDevice::Keyboard;
};

}  // namespace ss
