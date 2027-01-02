// SPDX-License-Identifier: Apache-2.0
#include "Backends/WineBSD/WineInstallation.hpp"

#include <unistd.h>

namespace protonbsd::winebsd {
namespace {

bool isComplete(const WineInstallation& installation) {
    return ::access(installation.wine().c_str(), X_OK) == 0 &&
           ::access(installation.server().c_str(), X_OK) == 0;
}

} // namespace

core::Result<WineInstallation> findWine(const std::optional<std::filesystem::path>& requested) {
    if (requested) {
        const WineInstallation installation{*requested};
        if (installation.root.is_absolute() && isComplete(installation))
            return installation;
        return core::Error{core::ErrorCode::Unavailable,
                           "no Wine in '" + requested->string() +
                               "' (expected bin/wine and bin/wineserver in an absolute path)"};
    }
    for (const char* root : {"/usr/local/wine-proton", "/usr/local"})
        if (const WineInstallation installation{root}; isComplete(installation))
            return installation;
    return core::Error{core::ErrorCode::Unavailable,
                       "Wine is not installed. Install it with: pkg install wine-proton"};
}

} // namespace protonbsd::winebsd
