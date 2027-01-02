// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace protonbsd::platform {

/// Configuration files are small; the limit stops a wrong path (a disk image,
/// /dev/zero) from filling the memory.
inline constexpr std::size_t maximumConfigurationSize = 1024 * 1024;

/// Reads a regular file. NotFound when it does not exist.
[[nodiscard]] core::Result<std::string>
readFile(const std::filesystem::path& path, std::size_t maximumSize = maximumConfigurationSize);

/// Like readFile, but refuses a symbolic link and any file that somebody other
/// than root or the current user could have written.
[[nodiscard]] core::Result<std::string>
readTrustedFile(const std::filesystem::path& path,
                std::size_t maximumSize = maximumConfigurationSize);

/// Writes a temporary file next to `path`, then renames it over: a crash
/// leaves either the old content or the new one. The file is private (0600).
[[nodiscard]] core::Status writeFileAtomically(const std::filesystem::path& path,
                                               std::string_view content);

/// Creates a directory and its parents; the ones created are private (0700).
[[nodiscard]] core::Status createPrivateDirectories(const std::filesystem::path& path);

} // namespace protonbsd::platform
