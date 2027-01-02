// SPDX-License-Identifier: Apache-2.0
#include "Core/Configuration/ConfigurationCodec.hpp"
#include "Core/Domain/Identifier.hpp"

#include <doctest/doctest.h>

using namespace protonbsd::core;

TEST_SUITE("configuration") {
    TEST_CASE("identifiers cannot escape a directory") {
        for (const char* id : {"a", "half-life.2", "9_x"})
            CHECK_MESSAGE(isValidIdentifier(id), id);
        for (const char* id :
             {"", ".", "..", "a..b", "../a", "a/b", ".hidden", "-x", "A", "a b", "\xc3\xa9"})
            CHECK_MESSAGE(!isValidIdentifier(id), id);
        CHECK(isValidIdentifier(std::string(64, 'a')));
        CHECK_FALSE(isValidIdentifier(std::string(65, 'a')));
    }

    TEST_CASE("a game survives a round trip") {
        const Game game{"demo",
                        "D\xc3\xa9mo \"quoted\" \\ name",
                        "/games/it's here/demo.exe",
                        {"-w", "a b", ""},
                        {"winebsd", {{"DXVK_HUD", "fps"}, {"EMPTY", ""}}}};
        const auto parsed = parseGame(serializeGame(game), "test");
        REQUIRE(parsed);
        CHECK(parsed.value() == game);

        const Game minimal{"demo", "Demo", "/demo.exe", {}, {}};
        const auto parsedMinimal = parseGame(serializeGame(minimal), "test");
        REQUIRE(parsedMinimal);
        CHECK(parsedMinimal.value() == minimal);
    }

    TEST_CASE("mistakes in a file are reported with their place") {
        const auto message = [](const char* text) {
            const auto parsed = parseSettings(text, "config.toml");
            REQUIRE_FALSE(parsed);
            CHECK(parsed.error().code == ErrorCode::InvalidData);
            return parsed.error().message;
        };
        CHECK(message("schema = 1\n[settings]\nbakend = 'x'") ==
              "config.toml: line 3: unknown key 'bakend'");
        CHECK(message("schema = 1\nx = = 2").starts_with("config.toml: line 2: "));
        CHECK(message("") == "config.toml: missing integer key 'schema'");
        CHECK(message("schema = 2") == "config.toml: unsupported schema 2");
        message("schema = 1\nsettings = 3");
        message("schema = 1\n[settings]\nbackend = 3");
        message("schema = 1\n[settings]\nbackend = '../x'");
        message("schema = 1\n[settings.environment]\nA = 3");
        message("schema = 1\n[settings.environment]\n'A B' = 'x'");
    }

    TEST_CASE("invalid games are refused") {
        const std::string valid = "schema = 1\nid = 'a'\nname = 'A'\nexecutable = '/a.exe'\n";
        CHECK(parseGame(valid, "t"));
        CHECK_FALSE(parseGame("schema = 1\nname = 'A'\nexecutable = '/a.exe'", "t"));
        CHECK_FALSE(parseGame("schema = 1\nid = 'a'\nname = 'A'\nexecutable = 'a.exe'", "t"));
        CHECK_FALSE(parseGame(valid + "arguments = 'x'", "t"));
        CHECK_FALSE(parseGame(valid + "arguments = [1]", "t"));
    }

    TEST_CASE("the closest level wins, key by key") {
        const Settings system{"winebsd", {{"A", "system"}, {"B", "system"}}};
        const Settings game{std::nullopt, {{"B", "game"}}};
        const Settings expected{"winebsd", {{"A", "system"}, {"B", "game"}}};
        CHECK(mergeSettings(system, game) == expected);
        CHECK(mergeSettings(system, {"hybrid", {}}).backend == "hybrid");
    }
}
