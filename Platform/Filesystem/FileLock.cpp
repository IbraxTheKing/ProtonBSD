// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/FileLock.hpp"

#include <cerrno>
#include <chrono>
#include <system_error>
#include <thread>
#include <utility>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace protonbsd::platform {

core::Result<FileLock> FileLock::acquire(const std::filesystem::path& path,
                                         const std::function<bool()>& cancelled) {
    const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0)
        return core::Error{core::ErrorCode::Io,
                           path.string() + ": " + std::generic_category().message(errno)};
    FileLock lock(fd);
    while (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        if (errno != EWOULDBLOCK && errno != EINTR)
            return core::Error{core::ErrorCode::Io,
                               path.string() + ": " + std::generic_category().message(errno)};
        if (cancelled())
            return core::Error{core::ErrorCode::Cancelled, "stopped"};
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return lock;
}

FileLock::FileLock(FileLock&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

FileLock::~FileLock() {
    if (fd_ >= 0)
        ::close(fd_);
}

} // namespace protonbsd::platform
