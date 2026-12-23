#include "core/ScriptedInput.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace ss {

ScriptedInput ScriptedInput::fromFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open input script " + path);
    ScriptedInput s;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        Step step;
        std::string op;
        if (!(ls >> step.tick >> op)) continue;
        ls >> step.arg;
        if (op == "quit") {
            s.quitTick_ = step.tick;
            continue;
        }
        if (op == "down") step.op = Step::Op::Down;
        else if (op == "up") step.op = Step::Op::Up;
        else if (op == "tap") step.op = Step::Op::Tap;
        else if (op == "shot") step.op = Step::Op::Shot;
        else throw std::runtime_error("input script: unknown command '" + op + "'");
        (step.op == Step::Op::Shot ? s.shots_ : s.steps_).push_back(step);
    }
    auto byTick = [](const Step& a, const Step& b) { return a.tick < b.tick; };
    std::stable_sort(s.steps_.begin(), s.steps_.end(), byTick);
    return s;
}

void ScriptedInput::set(const std::string& b, bool down, bool edge) {
    InputFrame& f = held_;
    float axis = down ? 1.0f : 0.0f;
    if (b == "left") {
        f.moveX = down ? -1.0f : (f.moveX < 0.0f ? 0.0f : f.moveX);
        if (edge && down) f.leftPressed = true;
    } else if (b == "right") {
        f.moveX = down ? 1.0f : (f.moveX > 0.0f ? 0.0f : f.moveX);
        if (edge && down) f.rightPressed = true;
    } else if (b == "up") {
        f.moveY = down ? -1.0f : 0.0f;
        if (edge && down) f.upPressed = true;
    } else if (b == "down") {
        f.moveY = axis;
        if (edge && down) f.downPressed = true;
    } else if (b == "pause") {
        if (edge && down) f.pausePressed = true;
    } else if (b == "map") {
        if (edge && down) f.mapPressed = true;
    } else if (b == "back") {
        if (edge && down) f.backPressed = true;
    }
    else if (b == "jump") {
        f.jumpHeld = down;
        if (edge && down) f.jumpPressed = true;
        if (edge && !down) f.jumpReleased = true;
    } else if (b == "attack") {
        if (edge && down) f.attackPressed = true;
    } else if (b == "dash") {
        if (edge && down) f.dashPressed = true;
    } else if (b == "heal") f.healHeld = down;
    else if (b == "confirm") {
        if (edge && down) f.confirmPressed = true;
    } else if (b == "dev") {
        if (edge && down) f.devPressed = true;
    }
}

InputFrame ScriptedInput::sample(int tick) {
    std::vector<std::string> release;
    while (next_ < steps_.size() && steps_[next_].tick <= tick) {
        const Step& s = steps_[next_++];
        if (s.op == Step::Op::Down || s.op == Step::Op::Tap) set(s.arg, true, true);
        if (s.op == Step::Op::Up) set(s.arg, false, true);
        if (s.op == Step::Op::Tap) release.push_back(s.arg);
    }
    InputFrame out = held_;
    // Edges live for exactly one tick.
    held_.jumpPressed = held_.jumpReleased = held_.attackPressed = held_.dashPressed = false;
    held_.confirmPressed = held_.backPressed = held_.devPressed = false;
    held_.upPressed = held_.downPressed = held_.leftPressed = held_.rightPressed = false;
    held_.pausePressed = held_.mapPressed = held_.deletePressed = false;
    for (const std::string& b : release) set(b, false, false);
    if (!release.empty() && std::find(release.begin(), release.end(), "jump") != release.end()) held_.jumpReleased = true;
    return out;
}

std::vector<std::string> ScriptedInput::shotsDue(int tick) {
    std::vector<std::string> due;
    std::erase_if(shots_, [&](const Step& s) {
        if (s.tick > tick) return false;
        due.push_back(s.arg);
        return true;
    });
    return due;
}

}  // namespace ss
