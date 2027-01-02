// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/Files.hpp"

#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <system_error>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace protonbsd::platform {
namespace {

using core::Error;
using core::ErrorCode;

class FileDescriptor {
public:
    explicit FileDescriptor(int fd) : fd_(fd) {}
    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;
    ~FileDescriptor() {
        if (fd_ >= 0)
            ::close(fd_);
    }
    [[nodiscard]] int get() const { return fd_; }
    [[nodiscard]] bool valid() const { return fd_ >= 0; }

private:
    int fd_;
};

Error systemError(const std::filesystem::path& path, int error) {
    auto code = ErrorCode::Io;
    if (error == ENOENT)
        code = ErrorCode::NotFound;
    else if (error == EACCES || error == EPERM)
        code = ErrorCode::PermissionDenied;
    return {code, path.string() + ": " + std::generic_category().message(error)};
}

core::Result<std::string> read(const std::filesystem::path& path, std::size_t maximumSize,
                               bool trusted) {
    // O_NONBLOCK: opening a FIFO by mistake must not hang.
    const int flags = O_RDONLY | O_CLOEXEC | O_NONBLOCK | (trusted ? O_NOFOLLOW : 0);
    const FileDescriptor file(::open(path.c_str(), flags));
    if (!file.valid())
        return systemError(path, errno);

    struct stat info {};
    if (::fstat(file.get(), &info) != 0)
        return systemError(path, errno);
    if (!S_ISREG(info.st_mode))
        return Error{ErrorCode::InvalidData, path.string() + ": not a regular file"};
    if (trusted) {
        if (info.st_uid != 0 && info.st_uid != ::geteuid())
            return Error{ErrorCode::PermissionDenied,
                         path.string() + ": owned by another user, ignored"};
        if ((info.st_mode & (S_IWGRP | S_IWOTH)) != 0)
            return Error{ErrorCode::PermissionDenied,
                         path.string() + ": writable by other users, ignored"};
    }

    std::string content;
    std::array<char, 16384> buffer{};
    while (true) {
        const auto count = ::read(file.get(), buffer.data(), buffer.size());
        if (count < 0) {
            if (errno == EINTR)
                continue;
            return systemError(path, errno);
        }
        if (count == 0)
            return content;
        content.append(buffer.data(), static_cast<std::size_t>(count));
        if (content.size() > maximumSize)
            return Error{ErrorCode::InvalidData, path.string() + ": file too large"};
    }
}

} // namespace

core::Result<std::string> readFile(const std::filesystem::path& path, std::size_t maximumSize) {
    return read(path, maximumSize, false);
}

core::Result<std::string> readTrustedFile(const std::filesystem::path& path,
                                          std::size_t maximumSize) {
    return read(path, maximumSize, true);
}

core::Status writeFileAtomically(const std::filesystem::path& path, std::string_view content) {
    auto temporary = path.string() + ".XXXXXX";
    const FileDescriptor file(::mkstemp(temporary.data())); // mode 0600
    if (!file.valid())
        return systemError(path, errno);

    const auto fail = [&](int error) {
        ::unlink(temporary.c_str());
        return systemError(path, error);
    };
    while (!content.empty()) {
        const auto count = ::write(file.get(), content.data(), content.size());
        if (count < 0) {
            if (errno == EINTR)
                continue;
            return fail(errno);
        }
        content.remove_prefix(static_cast<std::size_t>(count));
    }
    if (::fsync(file.get()) != 0 || ::rename(temporary.c_str(), path.c_str()) != 0)
        return fail(errno);
    return core::success();
}

core::Status createPrivateDirectories(const std::filesystem::path& path) {
    std::filesystem::path current;
    for (const auto& component : path) {
        current /= component;
        if (::mkdir(current.c_str(), 0700) == 0)
            continue;
        const int error = errno;
        // mkdir may answer EROFS or EACCES for a parent that already exists.
        std::error_code ignored;
        if (!std::filesystem::is_directory(current, ignored))
            return systemError(current, error);
    }
    return core::success();
}

} // namespace protonbsd::platform
