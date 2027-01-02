// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <chrono>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <sys/types.h>

namespace protonbsd::platform {

struct ProcessSpec {
    std::filesystem::path program; // absolute
    std::vector<std::string> arguments;
    std::map<std::string, std::string> environment; // the whole environment
    std::filesystem::path workingDirectory{};       // empty: that of the caller
    std::filesystem::path output{}; // file that receives stdout and stderr; empty: inherited
};

/// Environment of the current process.
[[nodiscard]] std::map<std::string, std::string> currentEnvironment();

/// Runs one process at a time, in its own process group, with /dev/null as
/// standard input: a signal from the terminal reaches the caller only, which
/// then decides how to stop the child.
class ProcessSupervisor {
public:
    /// Blocks until the process ends. Returns its exit status, or 128 plus the
    /// signal number, like a shell. Past the timeout, the group is killed and
    /// the result is an error.
    core::Result<int> run(const ProcessSpec& spec,
                          std::optional<std::chrono::milliseconds> timeout = std::nullopt);

    /// Kills the group of the running process, if any. Safe from any thread.
    void kill();

private:
    /// Collects the process once it has ended, blocking until then.
    core::Result<int> reap(pid_t pid);

    std::mutex mutex_; // guards running_, so that kill never hits a reused pid
    std::optional<pid_t> running_;
};

} // namespace protonbsd::platform
