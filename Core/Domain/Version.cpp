// SPDX-License-Identifier: Apache-2.0
#include "Core/Domain/Version.hpp"

#include <algorithm>
#include <charconv>
#include <optional>

namespace protonbsd::core {
namespace {

std::vector<std::string_view> split(std::string_view text, char separator) {
    std::vector<std::string_view> parts;
    while (true) {
        const auto position = text.find(separator);
        parts.push_back(text.substr(0, position));
        if (position == std::string_view::npos)
            return parts;
        text.remove_prefix(position + 1);
    }
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ')
        text.remove_suffix(1);
    return text;
}

bool isNumeric(std::string_view text) {
    return !text.empty() &&
           std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

bool hasLeadingZero(std::string_view text) { return text.size() > 1 && text.front() == '0'; }

std::optional<std::uint32_t> parseNumber(std::string_view text) {
    if (!isNumeric(text) || hasLeadingZero(text))
        return std::nullopt;
    std::uint32_t value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size())
        return std::nullopt;
    return value;
}

bool isPrereleaseIdentifier(std::string_view text) {
    return !text.empty() && !(isNumeric(text) && hasLeadingZero(text)) &&
           std::all_of(text.begin(), text.end(), [](char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                      c == '-';
           });
}

std::strong_ordering comparePrereleaseIdentifier(const std::string& a, const std::string& b) {
    const bool numericA = isNumeric(a);
    const bool numericB = isNumeric(b);
    if (numericA != numericB)
        return numericA ? std::strong_ordering::less : std::strong_ordering::greater;
    // No leading zeros, so for two numbers the longer one is the greater one.
    if (numericA && a.size() != b.size())
        return a.size() <=> b.size();
    return a.compare(b) <=> 0;
}

} // namespace

Result<Version> Version::parse(std::string_view text) {
    const Error invalid{ErrorCode::InvalidArgument,
                        "invalid version '" + std::string(text) + "' (expected MAJOR.MINOR.PATCH)"};
    const auto withoutBuild = text.substr(0, text.find('+'));
    const auto dash = withoutBuild.find('-');
    const auto numbers = split(withoutBuild.substr(0, dash), '.');
    if (numbers.size() != 3)
        return invalid;

    const auto major = parseNumber(numbers[0]);
    const auto minor = parseNumber(numbers[1]);
    const auto patch = parseNumber(numbers[2]);
    if (!major || !minor || !patch)
        return invalid;

    Version version{*major, *minor, *patch, {}};
    if (dash != std::string_view::npos) {
        for (const auto part : split(withoutBuild.substr(dash + 1), '.')) {
            if (!isPrereleaseIdentifier(part))
                return invalid;
            version.prerelease.emplace_back(part);
        }
    }
    return version;
}

std::string Version::toString() const {
    auto text = std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
    for (std::size_t i = 0; i < prerelease.size(); ++i)
        text += (i == 0 ? "-" : ".") + prerelease[i];
    return text;
}

std::strong_ordering Version::operator<=>(const Version& other) const {
    if (const auto order = major <=> other.major; order != 0)
        return order;
    if (const auto order = minor <=> other.minor; order != 0)
        return order;
    if (const auto order = patch <=> other.patch; order != 0)
        return order;
    // A prerelease comes before the release it leads to.
    if (prerelease.empty() != other.prerelease.empty())
        return prerelease.empty() ? std::strong_ordering::greater : std::strong_ordering::less;
    const auto common = std::min(prerelease.size(), other.prerelease.size());
    for (std::size_t i = 0; i < common; ++i)
        if (const auto order = comparePrereleaseIdentifier(prerelease[i], other.prerelease[i]);
            order != 0)
            return order;
    return prerelease.size() <=> other.prerelease.size();
}

Result<VersionConstraint> VersionConstraint::parse(std::string_view text) {
    VersionConstraint constraint;
    for (auto part : split(text, ',')) {
        part = trim(part);
        Operator op = Operator::Equal;
        if (part.starts_with(">=")) {
            op = Operator::GreaterEqual;
            part.remove_prefix(2);
        } else if (part.starts_with("<=")) {
            op = Operator::LessEqual;
            part.remove_prefix(2);
        } else if (part.starts_with('>')) {
            op = Operator::Greater;
            part.remove_prefix(1);
        } else if (part.starts_with('<')) {
            op = Operator::Less;
            part.remove_prefix(1);
        } else if (part.starts_with('=')) {
            part.remove_prefix(1);
        }
        auto version = Version::parse(trim(part));
        if (!version)
            return Error{ErrorCode::InvalidArgument, "invalid version constraint '" +
                                                         std::string(text) +
                                                         "': " + version.error().message};
        constraint.comparators_.push_back({op, std::move(version).value()});
    }
    return constraint;
}

bool VersionConstraint::isSatisfiedBy(const Version& version) const {
    return std::all_of(comparators_.begin(), comparators_.end(), [&](const Comparator& c) {
        const auto order = version <=> c.version;
        switch (c.op) {
        case Operator::GreaterEqual: return order >= 0;
        case Operator::Greater: return order > 0;
        case Operator::LessEqual: return order <= 0;
        case Operator::Less: return order < 0;
        case Operator::Equal: return order == 0;
        }
        return false;
    });
}

std::string VersionConstraint::toString() const {
    std::string text;
    for (const auto& c : comparators_) {
        if (!text.empty())
            text += ", ";
        switch (c.op) {
        case Operator::GreaterEqual: text += ">="; break;
        case Operator::Greater: text += ">"; break;
        case Operator::LessEqual: text += "<="; break;
        case Operator::Less: text += "<"; break;
        case Operator::Equal: text += "="; break;
        }
        text += c.version.toString();
    }
    return text;
}

} // namespace protonbsd::core
