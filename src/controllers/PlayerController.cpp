#include "controllers/PlayerController.hpp"

namespace ss {

CommandList PlayerController::poll(const Actor&, const TickContext&) {
    CommandList out;
    out.push({Command::Kind::Move, frame_.moveX});
    out.push({Command::Kind::Look, frame_.moveY});
    if (frame_.jumpPressed) out.push({Command::Kind::Jump, 1.0f});
    if (!frame_.jumpHeld) out.push({Command::Kind::ReleaseJump, 1.0f});
    if (frame_.attackPressed) out.push({Command::Kind::Attack, 1.0f});
    if (frame_.dashPressed) out.push({Command::Kind::Dash, 1.0f});
    out.push({Command::Kind::Heal, frame_.healHeld ? 1.0f : 0.0f});
    // Edges belong to one tick only.
    frame_.jumpPressed = frame_.attackPressed = frame_.dashPressed = false;
    return out;
}

}  // namespace ss
