// SPDX-License-Identifier: Apache-2.0
#include "Platform/Process/ProcessSupervisor.hpp"

#include <cerrno>
#include <csignal>
#include <string_view>
#include <system_error>
#include <thread>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace protonbsd::platform {
namespace {

using core::Error;
using core::ErrorCode;

Error systemError(const std::string& subject, int error) {
    const auto code = error == ENOENT   ? ErrorCode::NotFound
                      : error == EACCES ? ErrorCode::PermissionDenied
                                        : ErrorCode::Io;
    return {code, subject + ": " + std::generic_category().message(error)};
}

/// The argument and environment blocks expected by exec.
std::vector<char*> pointersTo(std::vector<std::string>& strings) {
    std::vector<char*> pointers;
    pointers.reserve(strings.size() + 1);
    for (auto& string : strings)
        pointers.push_back(string.data());
    pointers.push_back(nullptr);
    return pointers;
}

struct SpawnSettings {
    posix_spawn_file_actions_t actions{};
    posix_spawnattr_t attributes{};

    SpawnSettings() {
        ::posix_spawn_file_actions_init(&actions);
        ::posix_spawnattr_init(&attributes);
    }
    SpawnSettings(const SpawnSettings&) = delete;
    SpawnSettings& operator=(const SpawnSettings&) = delete;
    ~SpawnSettings() {
        ::posix_spawn_file_actions_destroy(&actions);
        ::posix_spawnattr_destroy(&attributes);
    }
};

/// 0, or an errno value.
int spawn(const ProcessSpec& spec, pid_t& pid) {
    SpawnSettings settings;
    int error = ::posix_spawn_file_actions_addopen(&settings.actions, 0, "/dev/null", O_RDONLY, 0);
    if (error == 0 && !spec.output.empty()) {
        error = ::posix_spawn_file_actions_addopen(&settings.actions, 1, spec.output.c_str(),
                                                   O_WRONLY | O_CREAT | O_APPEND, 0600);
        if (error == 0)
            error = ::posix_spawn_file_actions_adddup2(&settings.actions, 1, 2);
    }
    if (error == 0 && !spec.workingDirectory.empty())
        error = ::posix_spawn_file_actions_addchdir_np(&settings.actions,
                                                       spec.workingDirectory.c_str());
    if (error != 0)
        return error;

    // The caller may block or ignore signals; the child starts afresh.
    sigset_t none;
    sigset_t handled;
    ::sigemptyset(&none);
    ::sigemptyset(&handled);
    for (const int signal : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGPIPE, SIGUSR1})
        ::sigaddset(&handled, signal);
    ::posix_spawnattr_setpgroup(&settings.attributes, 0);
    ::posix_spawnattr_setsigmask(&settings.attributes, &none);
    ::posix_spawnattr_setsigdefault(&settings.attributes, &handled);
    ::posix_spawnattr_setflags(
        &settings.attributes,
        static_cast<short>(POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF));

    std::vector<std::string> arguments{spec.program.string()};
    arguments.insert(arguments.end(), spec.arguments.begin(), spec.arguments.end());
    std::vector<std::string> environment;
    for (const auto& [name, value] : spec.environment)
        environment.push_back(name + "=" + value);
    return ::posix_spawn(&pid, spec.program.c_str(), &settings.actions, &settings.attributes,
                         pointersTo(arguments).data(), pointersTo(environment).data());
}

/// Waits for the end of the process without collecting it, so that its pid
/// stays reserved. 1: ended, 0: still running, -1: error in errno.
int waitForEnd(pid_t pid, bool block) {
    while (true) {
        siginfo_t info{};
        const int options = WEXITED | WNOWAIT | (block ? 0 : WNOHANG);
        if (::waitid(P_PID, static_cast<id_t>(pid), &info, options) == 0)
            return info.si_pid == pid ? 1 : 0;
        if (errno != EINTR)
            return -1;
    }
}

} // namespace

std::map<std::string, std::string> currentEnvironment() {
    std::map<std::string, std::string> environment;
    for (char** entry = environ; *entry != nullptr; ++entry) {
        const std::string_view text(*entry);
        const auto equals = text.find('=');
        if (equals != std::string_view::npos)
            environment.emplace(text.substr(0, equals), text.substr(equals + 1));
    }
    return environment;
}

core::Result<int> ProcessSupervisor::run(const ProcessSpec& spec,
                                         std::optional<std::chrono::milliseconds> timeout) {
    pid_t pid = -1;
    {
        const std::lock_guard lock(mutex_);
        if (running_)
            return Error{ErrorCode::Internal, "a process is already running"};
        if (const int error = spawn(spec, pid); error != 0)
            return systemError(spec.program.string(), error);
        running_ = pid;
    }

    // waitForEnd fails only if the child cannot be waited for, which reap reports.
    if (!timeout) {
        (void)waitForEnd(pid, true);
        return reap(pid);
    }
    const auto deadline = std::chrono::steady_clock::now() + *timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (waitForEnd(pid, false) != 0)
            return reap(pid);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    kill();
    (void)waitForEnd(pid, true);
    (void)reap(pid);
    return Error{ErrorCode::Unavailable, spec.program.filename().string() + " did not finish in " +
                                             std::to_string(timeout->count()) + " ms"};
}

core::Result<int> ProcessSupervisor::reap(pid_t pid) {
    const std::lock_guard lock(mutex_);
    running_.reset();
    int status = 0;
    while (::waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            return systemError("waitpid", errno);
    return WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status);
}

void ProcessSupervisor::kill() {
    const std::lock_guard lock(mutex_);
    if (running_)
        ::kill(-*running_, SIGKILL);
}

} // namespace protonbsd::platform
