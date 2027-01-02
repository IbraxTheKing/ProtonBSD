// SPDX-License-Identifier: Apache-2.0
#include "Application/LaunchManager/LaunchManager.hpp"
#include "Platform/Filesystem/FileGameRepository.hpp"
#include "Tests/Support.hpp"

#include <atomic>
#include <future>
#include <memory>

using namespace protonbsd;
using core::Error;
using core::ErrorCode;

namespace {

/// A registered game "demo", and two installed backends "first" and "second".
struct Fixture {
    tests::TemporaryDirectory directory;
    platform::FileGameRepository repository{directory.path() / "games"};
    application::GameManager games{repository};
    application::RuntimeManager runtimes{core::resolveModules(
        {tests::backendManifest("first"), tests::backendManifest("second")}, {"test"})};
    core::EventBus events;
    std::string journal;
    std::atomic<bool> started{false};
    core::EventBus::Subscription subscription = events.subscribe([this](const core::Event& event) {
        journal += event.type + " ";
        started = started || event.type == "launch.started";
    });
    core::Settings defaults;

    Fixture() {
        REQUIRE(
            games.add({"demo", "Demo", "/demo.exe", {"-game"}, {std::nullopt, {{"B", "game"}}}}));
    }

    void install(const std::string& id, int priority,
                 const std::function<void(tests::FakeBackend&)>& customize) {
        REQUIRE(runtimes.registerBackend(id, priority, [customize] {
            auto backend = std::make_unique<tests::FakeBackend>();
            customize(*backend);
            return backend;
        }));
    }

    core::Result<application::LaunchOutcome> launch(const application::LaunchRequest& request) {
        application::LaunchManager launcher(games, runtimes, events, defaults, "/prefixes");
        return launcher.launch(request);
    }
};

void returning(tests::FakeBackend& backend, int status) {
    backend.onLaunch = [status](const core::LaunchContext&) { return core::Result<int>(status); };
}

} // namespace

TEST_SUITE("launch") {
    TEST_CASE_FIXTURE(Fixture, "a launch gives the backend a complete context") {
        core::LaunchContext received;
        install("first", 0, [&](tests::FakeBackend& backend) {
            backend.onLaunch = [&](const core::LaunchContext& context) {
                received = context;
                return core::Result<int>(7);
            };
        });
        defaults.environment = {{"A", "default"}, {"B", "default"}, {"C", "default"}};
        const auto outcome = launch({"demo", {"-extra"}, {std::nullopt, {{"C", "request"}}}});
        REQUIRE(outcome);
        CHECK(outcome.value().backendId == "first");
        CHECK(outcome.value().exitStatus == 7);
        CHECK(received.prefix.path == "/prefixes/demo");
        CHECK(received.arguments == std::vector<std::string>{"-game", "-extra"});
        CHECK(received.environment == std::map<std::string, std::string>{
                                          {"A", "default"}, {"B", "game"}, {"C", "request"}});
        CHECK(journal == "launch.requested backend.selected launch.prepared launch.started "
                         "launch.diagnostics launch.finished ");
    }

    TEST_CASE_FIXTURE(Fixture, "automatic selection skips unusable backends") {
        install("first", 10, [](tests::FakeBackend& backend) {
            backend.onValidate = [] { return core::Status(Error{ErrorCode::Unavailable, "no"}); };
        });
        install("second", 1, [](tests::FakeBackend& backend) { returning(backend, 0); });
        const auto outcome = launch({"demo", {}, {}});
        REQUIRE(outcome);
        CHECK(outcome.value().backendId == "second");
    }

    TEST_CASE_FIXTURE(Fixture, "a requested backend is never replaced by another") {
        install("first", 10, [](tests::FakeBackend& backend) {
            backend.onInitialize = [] { return core::Status(Error{ErrorCode::Unavailable, "no"}); };
        });
        install("second", 1, [](tests::FakeBackend&) {});
        CHECK(launch({"demo", {}, {"first", {}}}).error().message == "backend 'first': no");
        CHECK(launch({"demo", {}, {"none", {}}}).error().code == ErrorCode::NotFound);
        CHECK(launch({"demo", {}, {"second", {}}}));
    }

    TEST_CASE_FIXTURE(Fixture, "a module without implementation is explained") {
        CHECK(launch({"demo", {}, {"first", {}}}).error().message ==
              "module 'first' has no backend implementation in this build");
        CHECK(launch({"demo", {}, {}}).error().code == ErrorCode::Unavailable);
        CHECK(journal == "launch.requested launch.failed launch.requested launch.failed ");
    }

    TEST_CASE_FIXTURE(Fixture, "failures still collect diagnostics") {
        install("first", 0, [](tests::FakeBackend& backend) {
            backend.onPrepare = [](const core::LaunchContext&) {
                return core::Status(Error{ErrorCode::Io, "disk full"});
            };
        });
        CHECK(launch({"demo", {}, {}}).error().message == "disk full");
        CHECK(journal == "launch.requested backend.selected launch.diagnostics launch.failed ");
    }

    TEST_CASE_FIXTURE(Fixture, "an exception in a backend becomes an error") {
        install("first", 0, [](tests::FakeBackend& backend) {
            backend.onLaunch = [](const core::LaunchContext&) -> core::Result<int> {
                throw std::runtime_error("boom");
            };
        });
        CHECK(launch({"demo", {}, {}}).error().code == ErrorCode::Internal);
    }

    TEST_CASE_FIXTURE(Fixture, "terminate reaches the running backend") {
        install("first", 0, [](tests::FakeBackend& backend) {
            backend.onLaunch = [&backend](const core::LaunchContext&) -> core::Result<int> {
                while (!backend.terminated)
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                return Error{ErrorCode::Cancelled, "stopped"};
            };
        });
        application::LaunchManager launcher(games, runtimes, events, defaults, "/prefixes");
        auto game =
            std::async(std::launch::async, [&] { return launcher.launch({"demo", {}, {}}); });
        REQUIRE(tests::eventually([&] { return started.load(); }));
        launcher.terminate();
        CHECK(game.get().error().code == ErrorCode::Cancelled);
        CHECK(launcher.launch({"demo", {}, {}}).error().code == ErrorCode::Cancelled);
    }

    TEST_CASE_FIXTURE(Fixture, "an unreadable game is not overwritten") {
        tests::write(directory.path() / "games" / "kept.toml", "hand-written, with a typo");
        CHECK(games.add({"kept", "K", "/k.exe", {}, {}}).error().code == ErrorCode::InvalidData);
        CHECK(games.add({"demo", "D", "/d.exe", {}, {}}).error().code == ErrorCode::AlreadyExists);
    }
}
