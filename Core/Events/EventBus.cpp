// SPDX-License-Identifier: Apache-2.0
#include "Core/Events/EventBus.hpp"

#include <mutex>
#include <utility>
#include <vector>

namespace protonbsd::core {

struct EventBus::State {
    std::mutex mutex;
    unsigned long nextId{1};
    std::map<unsigned long, Handler> handlers;
};

EventBus::Subscription::Subscription(std::weak_ptr<State> state, unsigned long id)
    : state_(std::move(state)), id_(id) {}

EventBus::Subscription::Subscription(Subscription&& other) noexcept
    : state_(std::move(other.state_)), id_(std::exchange(other.id_, 0)) {}

EventBus::Subscription& EventBus::Subscription::operator=(Subscription&& other) noexcept {
    if (this != &other) {
        reset();
        state_ = std::move(other.state_);
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}

EventBus::Subscription::~Subscription() { reset(); }

void EventBus::Subscription::reset() noexcept {
    if (const auto state = state_.lock(); state && id_ != 0) {
        const std::lock_guard lock(state->mutex);
        state->handlers.erase(id_);
    }
    id_ = 0;
}

EventBus::EventBus() : state_(std::make_shared<State>()) {}

EventBus::Subscription EventBus::subscribe(Handler handler) {
    const std::lock_guard lock(state_->mutex);
    const auto id = state_->nextId++;
    state_->handlers.emplace(id, std::move(handler));
    return {state_, id};
}

void EventBus::publish(const Event& event) const {
    // Handlers run without the lock, so they may publish or subscribe.
    std::vector<Handler> handlers;
    {
        const std::lock_guard lock(state_->mutex);
        for (const auto& [id, handler] : state_->handlers)
            handlers.push_back(handler);
    }
    for (const auto& handler : handlers) {
        try {
            handler(event);
        } catch (...) { // NOLINT(bugprone-empty-catch): see the class comment
        }
    }
}

} // namespace protonbsd::core
