// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>

namespace protonbsd::core {

enum class EventLevel { Info, Warning, Error };

struct Event {
    std::string type; // dotted name, such as "launch.started"
    EventLevel level{EventLevel::Info};
    std::map<std::string, std::string> fields;
};

[[nodiscard]] constexpr const char* toString(EventLevel level) noexcept {
    switch (level) {
    case EventLevel::Info: return "info";
    case EventLevel::Warning: return "warning";
    case EventLevel::Error: return "error";
    }
    return "info";
}

/// Synchronous publish/subscribe between modules. Safe to use from several
/// threads. A handler that throws does not disturb the publisher or the other
/// handlers.
class EventBus {
    struct State;

public:
    using Handler = std::function<void(const Event&)>;

    /// Unsubscribes on destruction. May outlive the bus.
    class [[nodiscard]] Subscription {
    public:
        Subscription() = default;
        Subscription(Subscription&& other) noexcept;
        Subscription& operator=(Subscription&& other) noexcept;
        ~Subscription();

    private:
        friend class EventBus;
        Subscription(std::weak_ptr<State> state, unsigned long id);
        void reset() noexcept;

        std::weak_ptr<State> state_;
        unsigned long id_{0};
    };

    EventBus();
    Subscription subscribe(Handler handler);
    void publish(const Event& event) const;

private:
    std::shared_ptr<State> state_;
};

} // namespace protonbsd::core
