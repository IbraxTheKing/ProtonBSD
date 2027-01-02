// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <string_view>

namespace protonbsd::core {

/// Game and module identifiers become file names, so the accepted alphabet is
/// deliberately narrow: [a-z0-9][a-z0-9._-]{0,63}, without "..".
[[nodiscard]] bool isValidIdentifier(std::string_view id) noexcept;

/// POSIX environment variable name: [A-Za-z_][A-Za-z0-9_]*
[[nodiscard]] bool isValidEnvironmentName(std::string_view name) noexcept;

} // namespace protonbsd::core
