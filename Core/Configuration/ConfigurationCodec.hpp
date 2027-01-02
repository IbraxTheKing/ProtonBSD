// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Configuration/Settings.hpp"
#include "Core/Domain/Game.hpp"
#include "Core/Domain/Result.hpp"

#include <string>
#include <string_view>

namespace protonbsd::core {

/// TOML representation of the configuration. `source` names the origin of the
/// text in error messages. Unknown keys are errors, so that a typo in a
/// hand-edited file is reported instead of silently ignored.
[[nodiscard]] Result<Settings> parseSettings(std::string_view text, const std::string& source);
[[nodiscard]] Result<Game> parseGame(std::string_view text, const std::string& source);
[[nodiscard]] std::string serializeGame(const Game& game);

} // namespace protonbsd::core
