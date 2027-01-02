// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <map>
#include <optional>
#include <string>

namespace protonbsd::core {

/// Settings that can be given at every level: system, user, game, command line.
/// An empty optional means "not decided at this level".
struct Settings {
    std::optional<std::string> backend;
    std::map<std::string, std::string> environment;

    bool operator==(const Settings&) const = default;
};

/// Applies `overlay` on top of `base`; the overlay wins key by key.
[[nodiscard]] Settings mergeSettings(Settings base, const Settings& overlay);

} // namespace protonbsd::core
