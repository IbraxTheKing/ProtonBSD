// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace protonbsd::platform {

/// Where ProtonBSD keeps its files, following the XDG base directories.
struct Paths {
    std::filesystem::path systemConfig; // settings of the machine
    std::filesystem::path userConfig;   // settings of the user
    std::filesystem::path games;
    std::filesystem::path prefixes;
    std::filesystem::path logs;
    std::filesystem::path modules; // manifests of the installed modules
};

using Environment = std::function<std::optional<std::string>(const std::string&)>;

[[nodiscard]] std::optional<std::string> processEnvironment(const std::string& name);

[[nodiscard]] core::Result<Paths> resolvePaths(const Environment& environment);

} // namespace protonbsd::platform
