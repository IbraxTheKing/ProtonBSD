// SPDX-License-Identifier: Apache-2.0
#include "Core/Configuration/ConfigurationCodec.hpp"

#include "Core/Domain/Identifier.hpp"

#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>

#include <cstdint>
#include <initializer_list>
#include <sstream>

namespace protonbsd::core {
namespace {

constexpr std::int64_t schemaVersion = 1;

Error invalid(const std::string& source, const std::string& message) {
    return {ErrorCode::InvalidData, source + ": " + message};
}

Result<toml::table> parseDocument(std::string_view text, const std::string& source) {
    auto parsed = toml::parse(text, std::string_view(source));
    if (!parsed) {
        const auto& position = parsed.error().source().begin;
        return invalid(source, "line " + std::to_string(position.line) + ": " +
                                   std::string(parsed.error().description()));
    }
    auto table = std::move(parsed).table();
    const auto schema = table["schema"].value_exact<std::int64_t>();
    if (!schema)
        return invalid(source, "missing integer key 'schema'");
    if (*schema != schemaVersion)
        return invalid(source, "unsupported schema " + std::to_string(*schema));
    return table;
}

Status rejectUnknownKeys(const toml::table& table, std::initializer_list<std::string_view> known,
                         const std::string& source) {
    for (const auto& [key, value] : table) {
        bool found = false;
        for (const auto name : known)
            found = found || key.str() == name;
        if (!found)
            return invalid(source, "line " + std::to_string(key.source().begin.line) +
                                       ": unknown key '" + std::string(key.str()) + "'");
    }
    return success();
}

Result<std::string> requireString(const toml::table& table, std::string_view key,
                                  const std::string& source) {
    auto value = table[key].value_exact<std::string>();
    if (!value)
        return invalid(source, "missing string key '" + std::string(key) + "'");
    return std::move(*value);
}

/// Reads [settings], which may be absent.
Result<Settings> readSettings(const toml::table& document, const std::string& source) {
    Settings settings;
    const auto* node = document.get("settings");
    if (node == nullptr)
        return settings;
    const auto* table = node->as_table();
    if (table == nullptr)
        return invalid(source, "'settings' must be a table");
    if (auto status = rejectUnknownKeys(*table, {"backend", "environment"}, source); !status)
        return status.error();

    if (table->contains("backend")) {
        auto backend = requireString(*table, "backend", source);
        if (!backend)
            return backend.error();
        if (!isValidIdentifier(backend.value()))
            return invalid(source, "invalid backend id '" + backend.value() + "'");
        settings.backend = std::move(backend).value();
    }
    if (const auto* environmentNode = table->get("environment")) {
        const auto* environment = environmentNode->as_table();
        if (environment == nullptr)
            return invalid(source, "'settings.environment' must be a table");
        for (const auto& [key, value] : *environment) {
            const std::string name(key.str());
            const auto text = value.value_exact<std::string>();
            if (!isValidEnvironmentName(name) || !text)
                return invalid(source, "environment variable '" + name +
                                           "' must have a valid name and a string value");
            settings.environment.emplace(name, *text);
        }
    }
    return settings;
}

} // namespace

Result<Settings> parseSettings(std::string_view text, const std::string& source) {
    const auto document = parseDocument(text, source);
    if (!document)
        return document.error();
    if (auto status = rejectUnknownKeys(document.value(), {"schema", "settings"}, source); !status)
        return status.error();
    return readSettings(document.value(), source);
}

Result<Game> parseGame(std::string_view text, const std::string& source) {
    const auto document = parseDocument(text, source);
    if (!document)
        return document.error();
    const auto& table = document.value();
    if (auto status = rejectUnknownKeys(
            table, {"schema", "id", "name", "executable", "arguments", "settings"}, source);
        !status)
        return status.error();

    auto id = requireString(table, "id", source);
    if (!id)
        return id.error();
    auto name = requireString(table, "name", source);
    if (!name)
        return name.error();
    auto executable = requireString(table, "executable", source);
    if (!executable)
        return executable.error();
    auto settings = readSettings(table, source);
    if (!settings)
        return settings.error();

    Game game{std::move(id).value(),
              std::move(name).value(),
              std::move(executable).value(),
              {},
              std::move(settings).value()};
    if (const auto* node = table.get("arguments")) {
        const auto* array = node->as_array();
        if (array == nullptr)
            return invalid(source, "'arguments' must be an array of strings");
        for (const auto& element : *array) {
            const auto argument = element.value_exact<std::string>();
            if (!argument)
                return invalid(source, "'arguments' must be an array of strings");
            game.arguments.push_back(*argument);
        }
    }
    if (const auto status = validateGame(game); !status)
        return invalid(source, status.error().message);
    return game;
}

std::string serializeGame(const Game& game) {
    toml::table document{{"schema", schemaVersion},
                         {"id", game.id},
                         {"name", game.name},
                         {"executable", game.executable.string()}};
    if (!game.arguments.empty()) {
        toml::array arguments;
        for (const auto& argument : game.arguments)
            arguments.push_back(argument);
        document.insert("arguments", std::move(arguments));
    }
    toml::table settings;
    if (game.settings.backend)
        settings.insert("backend", *game.settings.backend);
    if (!game.settings.environment.empty()) {
        toml::table environment;
        for (const auto& [name, value] : game.settings.environment)
            environment.insert(name, value);
        settings.insert("environment", std::move(environment));
    }
    if (!settings.empty())
        document.insert("settings", std::move(settings));

    std::ostringstream output;
    output << document << '\n';
    return output.str();
}

} // namespace protonbsd::core
