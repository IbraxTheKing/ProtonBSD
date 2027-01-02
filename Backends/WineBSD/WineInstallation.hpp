// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <filesystem>
#include <optional>

namespace protonbsd::winebsd {

/// A directory that holds bin/wine and bin/wineserver.
struct WineInstallation {
    std::filesystem::path root;

    [[nodiscard]] std::filesystem::path wine() const { return root / "bin" / "wine"; }
    [[nodiscard]] std::filesystem::path server() const { return root / "bin" / "wineserver"; }
};

/// With `requested`, only that directory is considered. Otherwise the
/// wine-proton package, then any other Wine package.
[[nodiscard]] core::Result<WineInstallation>
findWine(const std::optional<std::filesystem::path>& requested);

} // namespace protonbsd::winebsd
