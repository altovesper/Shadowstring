#include "core/Input.hpp"

#include <cmath>
#include <initializer_list>

#include "raylib.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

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

bool gTouch[static_cast<int>(TouchButton::Count)] = {};
bool gTouchUi = false;
bool gTouchUiAsked = false;

}  // namespace

void setTouchButton(TouchButton button, bool down) {
    auto i = static_cast<int>(button);
    if (i >= 0 && i < static_cast<int>(TouchButton::Count)) gTouch[i] = down;
    if (down) gTouchUi = true;
}

bool touchUi() {
    if (!gTouchUiAsked) {
        gTouchUiAsked = true;
#if defined(__EMSCRIPTEN__)
        // web/shell.html sets this before the game starts on touch screens.
        gTouchUi = gTouchUi || EM_ASM_INT({ return Module.ssIsTouch ? 1 : 0; }) != 0;
#endif
    }
    return gTouchUi;
}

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
    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_BACKSPACE);
    bool pause = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P);
    bool map = IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_M);
    bool del = IsKeyPressed(KEY_DELETE);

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
        bool padConfirm = padJumpPressed;
        bool padBack = IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        pause = pause || IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
        map = map || IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_LEFT);
        del = del || IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_UP);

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
    if (keyboardUsed) {
        lastDevice_ = InputDevice::Keyboard;
        touchUi();  // settle the page's answer first, so a key overrides it
        gTouchUi = false;
    }

    // Touch buttons from the page, merged as one more device.
    auto touch = [](TouchButton b) { return gTouch[static_cast<int>(b)]; };
    auto touchEdge = [&](TouchButton b) { return touch(b) && !prevTouch_[static_cast<int>(b)]; };
    if (touch(TouchButton::Left)) kx = -1.0f;
    if (touch(TouchButton::Right)) kx = 1.0f;
    if (touch(TouchButton::Up)) ky = -1.0f;
    if (touch(TouchButton::Down)) ky = 1.0f;
    jumpDown = jumpDown || touch(TouchButton::Jump);
    jumpPressed = jumpPressed || touchEdge(TouchButton::Jump);
    jumpReleased = jumpReleased || (!touch(TouchButton::Jump) && prevTouch_[static_cast<int>(TouchButton::Jump)]);
    attack = attack || touchEdge(TouchButton::Attack);
    dash = dash || touchEdge(TouchButton::Dash);
    heal = heal || touch(TouchButton::Heal);
    confirm = confirm || touchEdge(TouchButton::Jump);
    back = back || touchEdge(TouchButton::Dash);
    pause = pause || touchEdge(TouchButton::Pause);
    map = map || touchEdge(TouchButton::Map);
    del = del || touchEdge(TouchButton::Heal);  // empties a save slot on the slot screen
    for (int i = 0; i < static_cast<int>(TouchButton::Count); ++i) prevTouch_[i] = gTouch[i];

    // Direction edges for menus.
    upPressed_ = upPressed_ || (ky < 0.0f && prevY_ >= 0.0f);
    downPressed_ = downPressed_ || (ky > 0.0f && prevY_ <= 0.0f);
    leftPressed_ = leftPressed_ || (kx < 0.0f && prevX_ >= 0.0f);
    rightPressed_ = rightPressed_ || (kx > 0.0f && prevX_ <= 0.0f);
    prevX_ = kx;
    prevY_ = ky;
    pausePressed_ = pausePressed_ || pause;
    mapPressed_ = mapPressed_ || map;
    deletePressed_ = deletePressed_ || del;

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
    f.upPressed = upPressed_;
    f.downPressed = downPressed_;
    f.leftPressed = leftPressed_;
    f.rightPressed = rightPressed_;
    f.pausePressed = pausePressed_;
    f.mapPressed = mapPressed_;
    f.deletePressed = deletePressed_;
    jumpPressed_ = jumpReleased_ = attackPressed_ = dashPressed_ = confirmPressed_ = backPressed_ = devPressed_ = false;
    upPressed_ = downPressed_ = leftPressed_ = rightPressed_ = pausePressed_ = mapPressed_ = deletePressed_ = false;
    return f;
}

}  // namespace ss
