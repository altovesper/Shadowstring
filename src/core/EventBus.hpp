#pragma once

#include <functional>
#include <vector>

#include "core/GameEvent.hpp"

namespace ss {

class EventBus;

// Unsubscribes when destroyed, so a handler can never outlive its owner.
class Subscription {
public:
    Subscription() = default;
    Subscription(EventBus* bus, int token) : bus_(bus), token_(token) {}
    ~Subscription() { reset(); }
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;
    Subscription(Subscription&& o) noexcept : bus_(o.bus_), token_(o.token_) { o.bus_ = nullptr; }
    Subscription& operator=(Subscription&& o) noexcept {
        if (this != &o) {
            reset();
            bus_ = o.bus_;
            token_ = o.token_;
            o.bus_ = nullptr;
        }
        return *this;
    }
    void reset();

private:
    EventBus* bus_ = nullptr;
    int token_ = 0;
};

// Events are queued during a tick and delivered once at its end, so
// listeners (camera, HUD, audio) never change the world mid-resolution.
class EventBus {
public:
    using Handler = std::function<void(const GameEvent&)>;

    EventBus() { queue_.reserve(64); delivering_.reserve(64); }
    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    void publish(const GameEvent& event) { queue_.push_back(event); }
    [[nodiscard]] Subscription subscribe(EventKind kind, Handler handler);
    void dispatch();
    std::size_t pending() const { return queue_.size(); }

private:
    friend class Subscription;
    void unsubscribe(int token);

    struct Slot {
        int token;
        EventKind kind;
        Handler handler;
    };
    std::vector<Slot> slots_;
    std::vector<GameEvent> queue_;
    std::vector<GameEvent> delivering_;
    int nextToken_ = 1;
};

}  // namespace ss
