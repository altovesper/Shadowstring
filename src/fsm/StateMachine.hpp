#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "fsm/State.hpp"

namespace ss {

// Holds every state of an owner in a fixed table, built once, so changing
// state never allocates.
template <typename TOwner, typename TId, std::size_t N>
class StateMachine {
public:
    using StateType = State<TOwner, TId>;

    void add(TId id, std::unique_ptr<StateType> state) { states_[index(id)] = std::move(state); }

    void start(TOwner& owner, TId id) {
        current_ = id;
        ticksInState_ = 0;
        states_[index(id)]->enter(owner);
    }

    void change(TOwner& owner, TId next) {
        states_[index(current_)]->exit(owner);
        previous_ = current_;
        current_ = next;
        ticksInState_ = 0;
        states_[index(next)]->enter(owner);
    }

    void tick(TOwner& owner) {
        TId next = states_[index(current_)]->tick(owner);
        ++ticksInState_;
        if (next != current_) change(owner, next);
    }

    TId current() const { return current_; }
    TId previous() const { return previous_; }
    int ticksInState() const { return ticksInState_; }
    const char* currentName() const { return states_[index(current_)]->name(); }

private:
    static constexpr std::size_t index(TId id) { return static_cast<std::size_t>(id); }
    std::array<std::unique_ptr<StateType>, N> states_{};
    TId current_{};
    TId previous_{};
    int ticksInState_ = 0;
};

}  // namespace ss
