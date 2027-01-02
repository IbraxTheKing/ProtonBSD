// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <filesystem>
#include <functional>
#include <string>

namespace protonbsd::winebsd {

/// Layout of a prefix directory:
///   pfx/          what Wine calls the prefix (WINEPREFIX)
///   wine-version  the Wine that last prepared it; absent while incomplete
///   lock          held while it is created or updated
class WinePrefix {
public:
    enum class Action { Create, Update };

    explicit WinePrefix(std::filesystem::path directory) : directory_(std::move(directory)) {}

    [[nodiscard]] std::filesystem::path winePath() const { return directory_ / "pfx"; }

    /// Makes the prefix ready for `wineVersion`, calling `boot` only when
    /// something has to be done. Interrupted work is redone the next time.
    [[nodiscard]] core::Status prepare(const std::string& wineVersion,
                                       const std::function<core::Status(Action)>& boot,
                                       const std::function<bool()>& cancelled) const;

private:
    std::filesystem::path directory_;
};

/// Wine links folders such as Documents to those of the real home directory.
/// Replaces these links by folders of the prefix, so that a game only meets
/// the user's files if it goes looking for them.
[[nodiscard]] core::Status detachUserFolders(const std::filesystem::path& winePath);

} // namespace protonbsd::winebsd
