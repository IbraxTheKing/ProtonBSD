// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"
#include "Core/Domain/Version.hpp"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace protonbsd::core {

/// What a module declares about itself. Declaring is not being trusted:
/// ModuleResolver decides what may be activated.
struct ModuleManifest {
    std::string id;
    Version version;
    std::string type;
    std::vector<std::string> platforms;
    std::vector<std::string> interfaces;
    std::vector<std::string> features;
    std::map<std::string, VersionConstraint> dependencies;
    bool optional{true};
};

[[nodiscard]] Result<ModuleManifest> parseModuleManifest(std::string_view json,
                                                         const std::string& source);

} // namespace protonbsd::core
