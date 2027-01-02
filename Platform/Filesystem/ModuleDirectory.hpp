// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"
#include "Core/Modules/ModuleManifest.hpp"

#include <filesystem>
#include <vector>

namespace protonbsd::platform {

struct DiscoveredModules {
    std::vector<core::ModuleManifest> manifests;
    std::vector<core::Error> invalid;
};

/// Reads every <directory>/*.json that only root or the current user can
/// write. Nothing is executed: a manifest is only a declaration.
[[nodiscard]] DiscoveredModules discoverModules(const std::filesystem::path& directory);

} // namespace protonbsd::platform
