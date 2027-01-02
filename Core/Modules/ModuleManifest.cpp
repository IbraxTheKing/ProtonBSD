// SPDX-License-Identifier: Apache-2.0
#include "Core/Modules/ModuleManifest.hpp"

#include "Core/Domain/Identifier.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>

namespace protonbsd::core {
namespace {

using Json = nlohmann::json;

constexpr std::array<std::string_view, 8> knownKeys{
    "id", "version", "type", "platform", "implements", "provides", "dependencies", "optional"};

Error invalid(const std::string& source, const std::string& message) {
    return {ErrorCode::InvalidData, source + ": " + message};
}

Result<std::string> requireString(const Json& object, const char* key, const std::string& source) {
    const auto found = object.find(key);
    if (found == object.end() || !found->is_string() ||
        found->get_ref<const std::string&>().empty())
        return invalid(source, std::string("'") + key + "' must be a non-empty string");
    return found->get<std::string>();
}

Result<std::vector<std::string>> readStrings(const Json& object, const char* key, bool required,
                                             const std::string& source) {
    const Error error =
        invalid(source, std::string("'") + key + "' must be a non-empty array of strings");
    const auto found = object.find(key);
    if (found == object.end()) {
        if (required)
            return error;
        return std::vector<std::string>{};
    }
    if (!found->is_array() || (required && found->empty()))
        return error;
    std::vector<std::string> values;
    for (const auto& element : *found) {
        if (!element.is_string())
            return error;
        values.push_back(element.get<std::string>());
    }
    return values;
}

} // namespace

Result<ModuleManifest> parseModuleManifest(std::string_view json, const std::string& source) {
    const auto document = Json::parse(json, nullptr, /*allow_exceptions=*/false);
    if (document.is_discarded())
        return invalid(source, "not valid JSON");
    if (!document.is_object())
        return invalid(source, "the manifest must be a JSON object");
    for (const auto& item : document.items())
        if (std::find(knownKeys.begin(), knownKeys.end(), item.key()) == knownKeys.end())
            return invalid(source, "unknown key '" + item.key() + "'");

    ModuleManifest manifest;

    auto id = requireString(document, "id", source);
    if (!id)
        return id.error();
    if (!isValidIdentifier(id.value()))
        return invalid(source, "invalid module id '" + id.value() + "'");
    manifest.id = std::move(id).value();

    const auto versionText = requireString(document, "version", source);
    if (!versionText)
        return versionText.error();
    auto version = Version::parse(versionText.value());
    if (!version)
        return invalid(source, version.error().message);
    manifest.version = std::move(version).value();

    auto type = requireString(document, "type", source);
    if (!type)
        return type.error();
    manifest.type = std::move(type).value();

    auto platforms = readStrings(document, "platform", true, source);
    if (!platforms)
        return platforms.error();
    manifest.platforms = std::move(platforms).value();

    auto interfaces = readStrings(document, "implements", false, source);
    if (!interfaces)
        return interfaces.error();
    manifest.interfaces = std::move(interfaces).value();

    auto features = readStrings(document, "provides", false, source);
    if (!features)
        return features.error();
    manifest.features = std::move(features).value();

    if (const auto found = document.find("dependencies"); found != document.end()) {
        if (!found->is_object())
            return invalid(source, "'dependencies' must be an object");
        for (const auto& item : found->items()) {
            if (!isValidIdentifier(item.key()) || !item.value().is_string())
                return invalid(source, "dependency '" + item.key() +
                                           "' must map a module id to a version constraint");
            auto constraint = VersionConstraint::parse(item.value().get<std::string>());
            if (!constraint)
                return invalid(source, constraint.error().message);
            manifest.dependencies.emplace(item.key(), std::move(constraint).value());
        }
    }

    if (const auto found = document.find("optional"); found != document.end()) {
        if (!found->is_boolean())
            return invalid(source, "'optional' must be true or false");
        manifest.optional = found->get<bool>();
    }
    return manifest;
}

} // namespace protonbsd::core
