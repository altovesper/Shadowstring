#pragma once

#include "core/Command.hpp"
#include "entities/TickContext.hpp"

namespace ss {

class Actor;

// Produces the commands an actor executes this tick. The hero, the AI and
// input replays all drive actors through this one interface.
class Controller {
public:
    virtual ~Controller() = default;
    virtual CommandList poll(const Actor& actor, const TickContext& ctx) = 0;
};

}  // namespace ss
