// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/FileGameRepository.hpp"
#include "Platform/Filesystem/Files.hpp"
#include "Platform/Filesystem/ModuleDirectory.hpp"
#include "Platform/Filesystem/Paths.hpp"
#include "Platform/Filesystem/SessionLog.hpp"
#include "Tests/Support.hpp"

#include <nlohmann/json.hpp>

#include <map>

namespace fs = std::filesystem;
using namespace protonbsd;
using core::ErrorCode;

TEST_SUITE("filesystem") {
    TEST_CASE("paths follow the XDG variables") {
        std::map<std::string, std::string> variables{{"HOME", "/home/me"}};
        const auto environment = [&](const std::string& name) {
            const auto found = variables.find(name);
            return found == variables.end() ? std::nullopt : std::optional(found->second);
        };
        auto paths = platform::resolvePaths(environment);
        REQUIRE(paths);
        CHECK(paths.value().games == "/home/me/.config/protonbsd/games");
        CHECK(paths.value().prefixes == "/home/me/.local/share/protonbsd/prefixes");
        CHECK(paths.value().logs == "/home/me/.local/state/protonbsd/logs");

        variables["XDG_DATA_HOME"] = "/data";
        variables["XDG_CONFIG_HOME"] = "relative";
        paths = platform::resolvePaths(environment);
        REQUIRE(paths);
        CHECK(paths.value().prefixes == "/data/protonbsd/prefixes");
        CHECK(paths.value().games == "/home/me/.config/protonbsd/games");

        variables.clear();
        CHECK_FALSE(platform::resolvePaths(environment));
    }

    TEST_CASE("files are private, replaced whole, and leave no temporary") {
        const tests::TemporaryDirectory directory;
        const auto path = directory.path() / "a" / "b" / "file";
        REQUIRE(platform::createPrivateDirectories(path.parent_path()));
        REQUIRE(platform::writeFileAtomically(path, "a longer first content"));
        REQUIRE(platform::writeFileAtomically(path, "second"));
        const auto content = platform::readFile(path);
        REQUIRE(content);
        CHECK(content.value() == "second");
        CHECK(fs::status(path).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
        CHECK(fs::status(path.parent_path()).permissions() == fs::perms::owner_all);
        CHECK(std::distance(fs::directory_iterator(path.parent_path()), fs::directory_iterator()) ==
              1);
        CHECK_FALSE(platform::createPrivateDirectories(path / "below-a-file"));
    }

    TEST_CASE("only regular files of a sane size are read") {
        const tests::TemporaryDirectory directory;
        tests::write(directory.path() / "big", std::string(100, 'x'));
        CHECK(platform::readFile(directory.path() / "big", 100));
        CHECK_FALSE(platform::readFile(directory.path() / "big", 99));
        CHECK_FALSE(platform::readFile(directory.path()));
        CHECK(platform::readFile(directory.path() / "none").error().code == ErrorCode::NotFound);
    }

    TEST_CASE("the repository stores, lists and removes games") {
        const tests::TemporaryDirectory directory;
        platform::FileGameRepository repository(directory.path() / "games");
        const auto empty = repository.list();
        REQUIRE(empty);
        CHECK(empty.value().games.empty());

        REQUIRE(repository.save({"b", "B", "/b.exe", {}, {}}));
        REQUIRE(repository.save({"a", "A", "/a.exe", {}, {}}));
        tests::write(directory.path() / "games" / "broken.toml", "schema = 1");
        fs::copy_file(directory.path() / "games" / "a.toml",
                      directory.path() / "games" / "renamed.toml");

        const auto listing = repository.list();
        REQUIRE(listing);
        REQUIRE(listing.value().games.size() == 2);
        CHECK(listing.value().games[0].id == "a");
        CHECK(listing.value().invalid.size() == 2);

        CHECK_FALSE(repository.save({"../evil", "E", "/e.exe", {}, {}}));
        CHECK(repository.remove("a"));
        CHECK(repository.remove("a").error().code == ErrorCode::NotFound);
        CHECK(repository.load("a").error().code == ErrorCode::NotFound);
    }

    TEST_CASE("manifests that others could have written are ignored") {
        const tests::TemporaryDirectory directory;
        const auto manifest = [](const std::string& id) {
            return R"({"id":")" + id + R"(","version":"1.0.0","type":"tool","platform":["test"]})";
        };
        const auto mode = [&](const char* name, fs::perms permissions) {
            tests::write(directory.path() / name, manifest("m"));
            fs::permissions(directory.path() / name, permissions);
        };
        mode("good.json", fs::perms(0644));
        mode("world.json", fs::perms(0646));
        mode("group.json", fs::perms(0664));
        fs::create_symlink(directory.path() / "good.json", directory.path() / "link.json");
        tests::write(directory.path() / "ignored.txt", "not a manifest");

        const auto modules = platform::discoverModules(directory.path());
        CHECK(modules.manifests.size() == 1);
        CHECK(modules.invalid.size() == 3);
        CHECK(platform::discoverModules(directory.path() / "none").invalid.empty());
    }

    TEST_CASE("each run has its own structured log") {
        const tests::TemporaryDirectory directory;
        CHECK(platform::latestLog(directory.path(), "demo").error().code == ErrorCode::NotFound);
        core::EventBus events;
        auto log = platform::SessionLog::open(directory.path(), "demo", events);
        REQUIRE(log);
        events.publish({"test", core::EventLevel::Warning, {{"text", "bad \xff byte"}}});
        const auto path = log.value()->path();
        CHECK(fs::status(path).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
        const auto latest = platform::latestLog(directory.path(), "demo");
        REQUIRE(latest);
        CHECK(latest.value() == path);
        const auto line = nlohmann::json::parse(platform::readFile(path).value());
        CHECK(line["type"] == "test");
        CHECK(line["level"] == "warning");
    }
}
