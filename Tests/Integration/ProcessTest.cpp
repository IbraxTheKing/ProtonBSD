// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/FileLock.hpp"
#include "Platform/Filesystem/Files.hpp"
#include "Platform/Process/ProcessSupervisor.hpp"
#include "Platform/Process/TerminationWatcher.hpp"
#include "Tests/Support.hpp"

#include <atomic>
#include <future>

#include <unistd.h>

using namespace protonbsd;
using namespace std::chrono_literals;
using core::ErrorCode;

namespace {

core::Result<int> shell(const std::string& script, const std::filesystem::path& output = {}) {
    return platform::ProcessSupervisor().run(
        {"/bin/sh", {"-c", script}, {{"A", "b c"}}, "/", output}, 10s);
}

} // namespace

TEST_SUITE("process") {
    TEST_CASE("exit statuses are reported like a shell does") {
        CHECK(shell("exit 7").value() == 7);
        CHECK(shell("kill -9 $$").value() == 137);
        const auto missing = platform::ProcessSupervisor().run({"/none", {}, {}});
        REQUIRE_FALSE(missing);
        CHECK(missing.error().code == ErrorCode::NotFound);
    }

    TEST_CASE("environment, directory, input and output are controlled") {
        const tests::TemporaryDirectory directory;
        const auto output = directory.path() / "output";
        REQUIRE(shell("echo \"$A $(pwd)\"; echo error >&2; cat; test -z \"$HOME\"", output));
        CHECK(platform::readFile(output).value() == "b c /\nerror\n");
    }

    TEST_CASE("a process that takes too long is killed with its group") {
        platform::ProcessSupervisor supervisor;
        const auto start = std::chrono::steady_clock::now();
        CHECK_FALSE(supervisor.run({"/bin/sh", {"-c", "sleep 30 & wait"}, {}}, 100ms));
        CHECK(std::chrono::steady_clock::now() - start < 5s);
        CHECK(supervisor.run({"/bin/sh", {"-c", "exit 3"}, {}}).value() == 3);
    }

    TEST_CASE("kill ends a process run by another thread") {
        const tests::TemporaryDirectory directory;
        const auto output = directory.path() / "output";
        platform::ProcessSupervisor supervisor;
        supervisor.kill(); // harmless when nothing runs
        auto running = std::async(std::launch::async, [&] {
            return supervisor.run({"/bin/sh", {"-c", "echo up; exec sleep 30"}, {}, {}, output});
        });
        REQUIRE(tests::eventually([&] {
            const auto text = platform::readFile(output);
            return text && text.value() == "up\n";
        }));
        supervisor.kill();
        CHECK(running.get().value() == 137);
    }

    TEST_CASE("termination signals reach the handler, and only while watched") {
        std::atomic<int> count{0};
        {
            const platform::TerminationWatcher watcher([&] { ++count; });
            ::kill(::getpid(), SIGTERM);
            REQUIRE(tests::eventually([&] { return count == 1; }));
            ::kill(::getpid(), SIGINT);
            REQUIRE(tests::eventually([&] { return count == 2; }));
            // A child must not inherit the blocked signals.
            CHECK(shell("kill -TERM $$; exit 0").value() == 128 + SIGTERM);
        }
        sigset_t blocked;
        REQUIRE(::pthread_sigmask(SIG_SETMASK, nullptr, &blocked) == 0);
        CHECK(sigismember(&blocked, SIGTERM) == 0);
    }

    TEST_CASE("a lock excludes others until it is released") {
        const tests::TemporaryDirectory directory;
        const auto path = directory.path() / "lock";
        const auto now = [] { return true; };
        {
            const auto lock = platform::FileLock::acquire(path, now);
            REQUIRE(lock);
            const auto second = platform::FileLock::acquire(path, now);
            REQUIRE_FALSE(second);
            CHECK(second.error().code == ErrorCode::Cancelled);
        }
        CHECK(platform::FileLock::acquire(path, now));
    }
}
