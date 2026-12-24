#pragma once

namespace ss {

// One behaviour of an owner. tick() returns the id of the state to be in
// next; returning its own id stays. Transitions are explicit, so there is
// no pile of boolean flags deciding what an actor is doing.
template <typename TOwner, typename TId>
class State {
public:
    virtual ~State() = default;
    virtual void enter(TOwner&) {}
    virtual TId tick(TOwner& owner) = 0;
    virtual void exit(TOwner&) {}
    virtual const char* name() const = 0;
};

}  // namespace ss
