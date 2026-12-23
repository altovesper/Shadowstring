#pragma once

#include "controllers/Controller.hpp"
#include "core/Input.hpp"

namespace ss {

// Turns one tick of device input into hero commands. Rebinding keys or
// adding touch controls never reaches past InputMapper.
class PlayerController final : public Controller {
public:
    void feed(const InputFrame& frame) { frame_ = frame; }
    CommandList poll(const Actor& actor, const TickContext& ctx) override;

private:
    InputFrame frame_{};
};

}  // namespace ss
