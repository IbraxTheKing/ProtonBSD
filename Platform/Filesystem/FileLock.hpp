// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <filesystem>
#include <functional>

namespace protonbsd::platform {

/// Exclusive lock between processes, released on destruction and by the
/// system if the program dies.
class FileLock {
public:
    /// Waits for the lock until `cancelled` returns true.
    [[nodiscard]] static core::Result<FileLock> acquire(const std::filesystem::path& path,
                                                        const std::function<bool()>& cancelled);

    FileLock(FileLock&& other) noexcept;
    FileLock& operator=(FileLock&&) = delete;
    ~FileLock();

private:
    explicit FileLock(int fd) : fd_(fd) {}
    int fd_;
};

} // namespace protonbsd::platform
