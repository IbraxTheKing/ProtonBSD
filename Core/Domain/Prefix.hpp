// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <filesystem>
#include <string>

namespace protonbsd::core {

/// The isolated Windows environment of one game. Creating and upgrading it is
/// the backend's job; the Core only knows where it lives and who owns it.
struct Prefix {
    std::string gameId;
    std::filesystem::path path;
};

} // namespace protonbsd::core
