#include "core/EventBus.hpp"

#include <algorithm>

namespace ss {

void Subscription::reset() {
    if (bus_ != nullptr) bus_->unsubscribe(token_);
    bus_ = nullptr;
}

Subscription EventBus::subscribe(EventKind kind, Handler handler) {
    int token = nextToken_++;
    slots_.push_back({token, kind, std::move(handler)});
    return Subscription(this, token);
}

void EventBus::unsubscribe(int token) {
    std::erase_if(slots_, [token](const Slot& s) { return s.token == token; });
}

void EventBus::dispatch() {
    // Handlers may publish follow-up events; those wait for the next dispatch.
    delivering_.swap(queue_);
    queue_.clear();
    for (const GameEvent& e : delivering_) {
        EventKind kind = kindOf(e);
        for (const Slot& s : slots_)
            if (s.kind == kind) s.handler(e);
    }
    delivering_.clear();
}

}  // namespace ss
