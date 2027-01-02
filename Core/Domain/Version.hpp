// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <compare>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace protonbsd::core {

/// Semantic version (semver.org 2.0.0). Build metadata is accepted and ignored.
struct Version {
    std::uint32_t major{0};
    std::uint32_t minor{0};
    std::uint32_t patch{0};
    std::vector<std::string> prerelease;

    [[nodiscard]] static Result<Version> parse(std::string_view text);
    [[nodiscard]] std::string toString() const;

    std::strong_ordering operator<=>(const Version& other) const;
    bool operator==(const Version& other) const = default;
};

/// Comma-separated comparators that must all hold, such as ">=1.0.0, <2.0.0".
/// Operators: >= > <= < =. A bare version means "=".
class VersionConstraint {
public:
    [[nodiscard]] static Result<VersionConstraint> parse(std::string_view text);
    [[nodiscard]] bool isSatisfiedBy(const Version& version) const;
    [[nodiscard]] std::string toString() const;

private:
    enum class Operator { GreaterEqual, Greater, LessEqual, Less, Equal };
    struct Comparator {
        Operator op;
        Version version;
    };
    std::vector<Comparator> comparators_;
};

} // namespace protonbsd::core
