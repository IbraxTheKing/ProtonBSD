// SPDX-License-Identifier: Apache-2.0
#include "Core/Configuration/Settings.hpp"

namespace protonbsd::core {

Settings mergeSettings(Settings base, const Settings& overlay) {
    if (overlay.backend)
        base.backend = overlay.backend;
    for (const auto& [name, value] : overlay.environment)
        base.environment.insert_or_assign(name, value);
    return base;
}

} // namespace protonbsd::core
