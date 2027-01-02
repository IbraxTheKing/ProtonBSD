// SPDX-License-Identifier: Apache-2.0
#include "Core/Events/EventBus.hpp"

#include <doctest/doctest.h>

#include <optional>
#include <stdexcept>

using namespace protonbsd::core;

TEST_SUITE("events") {
    TEST_CASE("subscriptions follow their lifetime") {
        EventBus bus;
        int count = 0;
        {
            auto subscription = bus.subscribe([&](const Event&) { ++count; });
            bus.publish({"a", EventLevel::Info, {}});
            auto moved = std::move(subscription);
            bus.publish({"b", EventLevel::Info, {}});
        }
        bus.publish({"c", EventLevel::Info, {}});
        CHECK(count == 2);
    }

    TEST_CASE("a failing handler does not stop the others") {
        EventBus bus;
        int count = 0;
        auto failing = bus.subscribe([](const Event&) { throw std::runtime_error("no"); });
        auto working = bus.subscribe([&](const Event&) { ++count; });
        bus.publish({"a", EventLevel::Info, {}});
        CHECK(count == 1);
    }

    TEST_CASE("a handler may publish and subscribe") {
        EventBus bus;
        int nested = 0;
        EventBus::Subscription late;
        auto subscription = bus.subscribe([&](const Event& event) {
            if (event.type != "outer")
                return;
            late = bus.subscribe([&](const Event&) { ++nested; });
            bus.publish({"inner", EventLevel::Info, {}});
        });
        bus.publish({"outer", EventLevel::Info, {}});
        CHECK(nested == 1);
    }

    TEST_CASE("a subscription may outlive the bus") {
        std::optional<EventBus> bus(std::in_place);
        auto subscription = bus->subscribe([](const Event&) {});
        bus.reset();
    }
}
