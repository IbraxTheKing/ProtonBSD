// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Modules/ModuleManifest.hpp"

#include <string>
#include <vector>

namespace protonbsd::core {

struct ModuleHost {
    std::string platform; // such as "freebsd-amd64"
};

struct RejectedModule {
    std::string id;
    std::string version;
    bool optional{true};
    std::string reason;
};

struct ModuleResolution {
    std::vector<ModuleManifest> active; // dependencies always come before dependents
    std::vector<RejectedModule> rejected;

    [[nodiscard]] bool isActive(const std::string& id) const;
    /// False when a module declared as mandatory could not be activated.
    [[nodiscard]] bool usable() const;
};

/// Decides which modules may be activated: right platform, known type,
/// implemented contracts, dependencies present at a suitable version and no
/// cycle. The outcome does not depend on the order of `manifests`.
[[nodiscard]] ModuleResolution resolveModules(std::vector<ModuleManifest> manifests,
                                              const ModuleHost& host);

} // namespace protonbsd::core
