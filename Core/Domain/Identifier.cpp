// SPDX-License-Identifier: Apache-2.0
#include "Core/Domain/Identifier.hpp"

#include <algorithm>

namespace protonbsd::core {
namespace {

constexpr bool isLower(char c) { return c >= 'a' && c <= 'z'; }
constexpr bool isUpper(char c) { return c >= 'A' && c <= 'Z'; }
constexpr bool isDigit(char c) { return c >= '0' && c <= '9'; }

} // namespace

bool isValidIdentifier(std::string_view id) noexcept {
    if (id.empty() || id.size() > 64 || !(isLower(id.front()) || isDigit(id.front())))
        return false;
    if (id.find("..") != std::string_view::npos)
        return false;
    return std::all_of(id.begin(), id.end(), [](char c) {
        return isLower(c) || isDigit(c) || c == '.' || c == '_' || c == '-';
    });
}

bool isValidEnvironmentName(std::string_view name) noexcept {
    if (name.empty() || isDigit(name.front()))
        return false;
    return std::all_of(name.begin(), name.end(),
                       [](char c) { return isLower(c) || isUpper(c) || isDigit(c) || c == '_'; });
}

} // namespace protonbsd::core
