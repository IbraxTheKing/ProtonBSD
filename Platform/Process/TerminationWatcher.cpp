// SPDX-License-Identifier: Apache-2.0
#include "Platform/Process/TerminationWatcher.hpp"

#include <utility>

#include <pthread.h>

namespace protonbsd::platform {

TerminationWatcher::TerminationWatcher(std::function<void()> handler) {
    sigset_t watched;
    ::sigemptyset(&watched);
    for (const int signal : {SIGINT, SIGTERM, SIGHUP, SIGUSR1}) // SIGUSR1 ends the thread
        ::sigaddset(&watched, signal);
    ::pthread_sigmask(SIG_BLOCK, &watched, &previous_);
    thread_ = std::thread([this, watched, handler = std::move(handler)] {
        while (true) {
            int received = 0;
            if (::sigwait(&watched, &received) != 0 || finished_)
                return;
            if (received != SIGUSR1)
                handler();
        }
    });
}

TerminationWatcher::~TerminationWatcher() {
    finished_ = true;
    ::pthread_kill(thread_.native_handle(), SIGUSR1);
    thread_.join();
    ::pthread_sigmask(SIG_SETMASK, &previous_, nullptr);
}

} // namespace protonbsd::platform
