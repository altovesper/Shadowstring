#include "core/Input.hpp"

#include <cmath>
#include <initializer_list>

#include "raylib.h"

namespace ss {
namespace {

bool anyDown(std::initializer_list<int> keys) {
    for (int k : keys)
        if (IsKeyDown(k)) return true;
    return false;
}

bool anyPressed(std::initializer_list<int> keys) {
    for (int k : keys)
        if (IsKeyPressed(k)) return true;
    return false;
}

bool anyReleased(std::initializer_list<int> keys) {
    for (int k : keys)
        if (IsKeyReleased(k)) return true;
    return false;
}

constexpr float kStickDeadzone = 0.3f;

}  // namespace

void InputMapper::poll() {
    // Keyboard, docs/FONDASI.md section 6.
    float kx = 0.0f;
    if (anyDown({KEY_A, KEY_LEFT})) kx -= 1.0f;
    if (anyDown({KEY_D, KEY_RIGHT})) kx += 1.0f;
    float ky = 0.0f;
    if (anyDown({KEY_W, KEY_UP})) ky -= 1.0f;
    if (anyDown({KEY_S, KEY_DOWN})) ky += 1.0f;
    bool jumpDown = anyDown({KEY_SPACE, KEY_Z});
    bool jumpPressed = anyPressed({KEY_SPACE, KEY_Z});
    bool jumpReleased = anyReleased({KEY_SPACE, KEY_Z});
    bool attack = anyPressed({KEY_J, KEY_X});
    bool dash = anyPressed({KEY_K, KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT, KEY_C});
    bool heal = anyDown({KEY_L, KEY_V});
    bool confirm = anyPressed({KEY_ENTER, KEY_KP_ENTER, KEY_SPACE, KEY_J});
    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P);

    bool keyboardUsed = kx != 0.0f || ky != 0.0f || jumpDown || attack || dash || heal || confirm;

    if (IsGamepadAvailable(0)) {
        constexpr int pad = 0;
        float sx = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
        float sy = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y);
        float gx = std::fabs(sx) > kStickDeadzone ? (sx > 0 ? 1.0f : -1.0f) : 0.0f;
        float gy = std::fabs(sy) > kStickDeadzone ? (sy > 0 ? 1.0f : -1.0f) : 0.0f;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) gx = -1.0f;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) gx = 1.0f;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_UP)) gy = -1.0f;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) gy = 1.0f;

        bool padJumpDown = IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        bool padJumpPressed = IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        bool padJumpReleased = IsGamepadButtonReleased(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        bool padAttack = IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
        // RT reports as an axis on some pads; treat it as a button edge.
        bool rt = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.5f ||
                  IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
        bool rb = IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
        bool padDashDown = rt || rb;
        bool padDash = padDashDown && !prevGamepadDash_;
        prevGamepadDash_ = padDashDown;
        bool padHeal = IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        bool padConfirm = padJumpPressed || IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
        bool padBack = IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT);

        bool padUsed = gx != 0.0f || gy != 0.0f || padJumpDown || padAttack || padDashDown || padHeal;
        if (padUsed) lastDevice_ = InputDevice::Gamepad;
        if (kx == 0.0f) kx = gx;
        if (ky == 0.0f) ky = gy;
        jumpDown = jumpDown || padJumpDown;
        jumpPressed = jumpPressed || padJumpPressed;
        jumpReleased = jumpReleased || padJumpReleased;
        attack = attack || padAttack;
        dash = dash || padDash;
        heal = heal || padHeal;
        confirm = confirm || padConfirm;
        back = back || padBack;
    }
    if (keyboardUsed) lastDevice_ = InputDevice::Keyboard;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) confirm = true;

    held_.moveX = kx;
    held_.moveY = ky;
    held_.jumpHeld = jumpDown;
    held_.healHeld = heal;
    jumpPressed_ = jumpPressed_ || jumpPressed;
    jumpReleased_ = jumpReleased_ || jumpReleased;
    attackPressed_ = attackPressed_ || attack;
    dashPressed_ = dashPressed_ || dash;
    confirmPressed_ = confirmPressed_ || confirm;
    backPressed_ = backPressed_ || back;
    devPressed_ = devPressed_ || IsKeyPressed(KEY_F6);
}

InputFrame InputMapper::sample() {
    InputFrame f = held_;
    f.jumpPressed = jumpPressed_;
    f.jumpReleased = jumpReleased_;
    f.attackPressed = attackPressed_;
    f.dashPressed = dashPressed_;
    f.confirmPressed = confirmPressed_;
    f.backPressed = backPressed_;
    f.devPressed = devPressed_;
    jumpPressed_ = jumpReleased_ = attackPressed_ = dashPressed_ = confirmPressed_ = backPressed_ = devPressed_ = false;
    return f;
}

}  // namespace ss
