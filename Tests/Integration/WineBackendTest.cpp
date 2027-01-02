// SPDX-License-Identifier: Apache-2.0
#include "Backends/WineBSD/WineBackend.hpp"
#include "Backends/WineBSD/WinePrefix.hpp"
#include "Platform/Filesystem/Files.hpp"
#include "Tests/Support.hpp"

#include <future>

namespace fs = std::filesystem;
using namespace protonbsd;
using core::ErrorCode;

namespace {

/// A directory with shell scripts in place of Wine, which write down how they
/// were called.
struct Fixture {
    tests::TemporaryDirectory directory;
    fs::path root = directory.path() / "wine";
    fs::path journal = directory.path() / "journal";
    fs::path output = directory.path() / "output";
    core::LaunchContext context{{"demo", "Demo", directory.path() / "game" / "demo.exe", {}, {}},
                                {"demo", directory.path() / "prefixes" / "demo"},
                                {"-w", "a b"},
                                {{"WINEDLLOVERRIDES", "d3d11=n"}},
                                output};
    winebsd::WineBackend backend{{root,
                                  {{"PATH", "/usr/bin:/bin"},
                                   {"JOURNAL", journal.string()},
                                   {"WINESERVER", "/other/wineserver"},
                                   {"WINEPREFIX", "/other"}}}};

    Fixture() {
        tests::write(context.game.executable, "MZ");
        script("wineserver", "echo \"server $*\" >> \"$JOURNAL\"");
        wine("9.0", "mkdir -p \"$WINEPREFIX/drive_c/users\"; : > \"$WINEPREFIX/system.reg\"",
             "exit 7");
    }

    void script(const std::string& name, const std::string& body) const {
        tests::write(root / "bin" / name, "#!/bin/sh\n" + body + "\n");
        fs::permissions(root / "bin" / name, fs::perms(0755));
    }

    void wine(const std::string& version, const std::string& boot, const std::string& game) const {
        script("wine", "case $1 in\n--version) echo 'a warning'; echo wine-" + version +
                           ";;\nwineboot) echo \"boot $2 [$WINEDLLOVERRIDES]\" >> \"$JOURNAL\"; " +
                           boot + ";;\n*) echo \"$(pwd) $*|$WINEPREFIX|$WINESERVER|" +
                           "$WINEDLLOVERRIDES\" >> \"$JOURNAL\"; " + game + ";;\nesac");
    }

    std::string takeJournal() const {
        const auto text = platform::readFile(journal);
        fs::remove(journal);
        return text ? text.value() : "";
    }
};

} // namespace

TEST_SUITE("winebsd") {
    TEST_CASE_FIXTURE(Fixture, "a game runs in its own prefix, created once") {
        REQUIRE(backend.initialize());
        REQUIRE(backend.validate());
        CHECK(backend.collectDiagnostics(context).facts["wine.version"] == "wine-9.0");

        REQUIRE(backend.prepare(context));
        CHECK(takeJournal() ==
              "boot --init [mscoree,mshtml=;winemenubuilder.exe=;d3d11=n]\nserver --wait\n");
        REQUIRE(backend.prepare(context));
        CHECK(takeJournal().empty());

        const auto prefix = (context.prefix.path / "pfx").string();
        const auto game = directory.path() / "game";
        CHECK(backend.launch(context).value() == 7);
        CHECK(takeJournal() == game.string() + " " + (game / "demo.exe").string() + " -w a b|" +
                                   prefix + "||winemenubuilder.exe=;d3d11=n\nserver --wait\n");
    }

    TEST_CASE_FIXTURE(Fixture, "another Wine updates the prefix") {
        REQUIRE(backend.initialize());
        REQUIRE(backend.validate());
        REQUIRE(backend.prepare(context));
        takeJournal();
        wine("10.0", "true", "true");
        winebsd::WineBackend newer{{root, {{"PATH", "/usr/bin:/bin"}, {"JOURNAL", journal}}}};
        REQUIRE(newer.initialize());
        REQUIRE(newer.validate());
        REQUIRE(newer.prepare(context));
        CHECK(takeJournal().starts_with("boot --update "));
    }

    TEST_CASE_FIXTURE(Fixture, "a failed creation is reported, then tried again") {
        REQUIRE(backend.initialize());
        REQUIRE(backend.validate());
        wine("9.0", "exit 1", "true");
        CHECK(backend.prepare(context).error().message == "wineboot failed with exit status 1");
        wine("9.0", "true", "true");
        CHECK(backend.prepare(context).error().message.starts_with("Wine did not create"));
        wine("9.0", "mkdir -p \"$WINEPREFIX/drive_c/users\"; : > \"$WINEPREFIX/system.reg\"",
             "true");
        takeJournal();
        CHECK(backend.prepare(context));
        CHECK(takeJournal().starts_with("boot --init "));
    }

    TEST_CASE_FIXTURE(Fixture, "a missing or broken Wine is explained") {
        winebsd::WineBackend missing{{directory.path() / "none", {}}};
        CHECK(missing.initialize().error().code == ErrorCode::Unavailable);
        script("wine", "echo 'ld-elf.so.1: libx not found'; exit 1");
        REQUIRE(backend.initialize());
        const auto status = backend.validate();
        REQUIRE_FALSE(status);
        CHECK(status.error().message.find("libx not found") != std::string::npos);
    }

    TEST_CASE_FIXTURE(Fixture, "terminate stops a running game, and a later start") {
        wine("9.0", "mkdir -p \"$WINEPREFIX/drive_c/users\"; : > \"$WINEPREFIX/system.reg\"",
             "echo running; exec sleep 30");
        REQUIRE(backend.initialize());
        REQUIRE(backend.validate());
        REQUIRE(backend.prepare(context));
        takeJournal();
        auto game = std::async(std::launch::async, [&] { return backend.launch(context); });
        REQUIRE(tests::eventually([&] {
            const auto text = platform::readFile(output);
            return text && text.value().find("running") != std::string::npos;
        }));
        backend.terminate(context);
        CHECK(game.get().error().code == ErrorCode::Cancelled);
        const auto calls = takeJournal();
        const auto polite = calls.find("boot --end-session");
        CHECK(polite != std::string::npos);
        CHECK(calls.find("server --kill") > polite);
        CHECK(backend.launch(context).error().code == ErrorCode::Cancelled);
    }

    TEST_CASE("folders of the user are detached from the prefix") {
        const tests::TemporaryDirectory directory;
        const auto home = directory.path() / "home" / "Documents";
        const auto user = directory.path() / "pfx" / "drive_c" / "users" / "me";
        tests::write(home / "private.txt", "private");
        fs::create_directories(user / "AppData" / "Roaming");
        fs::create_symlink(home, user / "Documents");
        fs::create_symlink(home, user / "AppData" / "Roaming" / "Templates");
        fs::create_symlink("AppData", user / "Inside");

        REQUIRE(winebsd::detachUserFolders(directory.path() / "pfx"));
        for (const auto& folder :
             {user / "Documents", user / "AppData" / "Roaming" / "Templates"}) {
            CHECK_FALSE(fs::is_symlink(folder));
            CHECK(fs::is_empty(folder));
        }
        CHECK(fs::is_symlink(user / "Inside"));
        CHECK(fs::exists(home / "private.txt"));
    }
}
