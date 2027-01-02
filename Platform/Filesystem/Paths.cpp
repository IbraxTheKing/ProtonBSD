// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/Paths.hpp"

#include <cstdlib>

namespace protonbsd::platform {
namespace fs = std::filesystem;

std::optional<std::string> processEnvironment(const std::string& name) {
    const char* value = std::getenv(name.c_str());
    return value == nullptr ? std::nullopt : std::optional<std::string>(value);
}

core::Result<Paths> resolvePaths(const Environment& environment) {
    const auto home = environment("HOME");
    const auto base = [&](const char* variable, const char* fallback) -> fs::path {
        // The XDG specification says to ignore relative paths.
        if (const auto value = environment(variable); value && fs::path(*value).is_absolute())
            return *value;
        return home ? fs::path(*home) / fallback : fs::path();
    };
    const auto config = base("XDG_CONFIG_HOME", ".config");
    const auto data = base("XDG_DATA_HOME", ".local/share");
    const auto state = base("XDG_STATE_HOME", ".local/state");
    if (!config.is_absolute() || !data.is_absolute() || !state.is_absolute())
        return core::Error{core::ErrorCode::InvalidArgument, "HOME must be an absolute path"};

    return Paths{
        fs::path(PROTONBSD_SYSCONFDIR) / "protonbsd" / "config.toml",
        config / "protonbsd" / "config.toml",
        config / "protonbsd" / "games",
        data / "protonbsd" / "prefixes",
        state / "protonbsd" / "logs",
        fs::path(PROTONBSD_DATADIR) / "protonbsd" / "modules",
    };
}

} // namespace protonbsd::platform
