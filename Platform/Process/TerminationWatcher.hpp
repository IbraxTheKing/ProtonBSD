// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <atomic>
#include <functional>
#include <thread>

#include <csignal>

namespace protonbsd::platform {

/// While it lives, SIGINT, SIGTERM and SIGHUP call `handler` on a separate
/// thread, an ordinary context where locks and allocations are allowed,
/// instead of ending the program. The signal mask applies to the thread that
/// creates the watcher and to the threads it starts afterwards.
class TerminationWatcher {
public:
    explicit TerminationWatcher(std::function<void()> handler);
    TerminationWatcher(const TerminationWatcher&) = delete;
    TerminationWatcher& operator=(const TerminationWatcher&) = delete;
    ~TerminationWatcher();

private:
    sigset_t previous_{};
    std::atomic<bool> finished_{false};
    std::thread thread_;
};

} // namespace protonbsd::platform
