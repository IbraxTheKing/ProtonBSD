// SPDX-License-Identifier: Apache-2.0
// Runs Tests/Windows/probe.c under a real Wine, through the same classes as the
// command line. See Tests/CMakeLists.txt for the options that enable it.
#include "Application/LaunchManager/LaunchManager.hpp"
#include "Backends/WineBSD/WineBackend.hpp"
#include "Platform/Filesystem/FileGameRepository.hpp"
#include "Platform/Filesystem/Files.hpp"
#include "Tests/Support.hpp"

#include <future>
#include <memory>

namespace fs = std::filesystem;
using namespace protonbsd;
using namespace std::chrono_literals;

namespace {

const fs::path programs = PROTONBSD_TEST_PROGRAMS;

/// One home and one prefix for the whole run: creating a prefix is slow.
struct Home {
    tests::TemporaryDirectory directory;
    Home() {
        tests::write(directory.path() / "Documents" / "private.txt", "private");
        fs::create_directories(directory.path() / "game dir");
        tests::write(directory.path() / "game dir" / "marker.txt", "");
    }
};
const Home& home() {
    static const Home instance;
    return instance;
}

struct Fixture {
    const fs::path& root = home().directory.path();
    fs::path program = root / "game dir" / "probe.exe";
    fs::path output = root / "output.txt";
    platform::FileGameRepository repository{root / "games"};
    application::GameManager games{repository};
    application::RuntimeManager runtimes{
        core::resolveModules({tests::backendManifest("winebsd")}, {"test"})};
    core::EventBus events;
    application::LaunchManager launcher{games, runtimes, events, {}, root / "prefixes"};

    Fixture() {
        fs::remove(output);
        use("probe64.exe");
        REQUIRE(repository.save({"probe", "Probe", program, {}, {}}));
        REQUIRE(runtimes.registerBackend("winebsd", 0, [this] {
            auto environment = platform::currentEnvironment();
            environment["HOME"] = root.string();
            environment.erase("TMPDIR"); // crashes the wineserver of Ubuntu 24.04
            return std::make_unique<winebsd::WineBackend>(
                winebsd::WineBackend::Options{PROTONBSD_TEST_WINE, std::move(environment)});
        }));
    }

    void use(const char* name) const {
        fs::copy_file(programs / name, program, fs::copy_options::overwrite_existing);
    }

    core::Result<int> run(const std::vector<std::string>& arguments,
                          const core::Settings& settings = {}) {
        const auto outcome = launcher.launch({"probe", arguments, settings, output});
        if (!outcome)
            return outcome.error();
        return outcome.value().exitStatus;
    }

    [[nodiscard]] std::string printed() const {
        const auto text = platform::readFile(output);
        return text ? text.value() : "";
    }
    [[nodiscard]] bool hasPrinted(const std::string& text) const {
        return printed().find(text) != std::string::npos;
    }
};

int status(const core::Result<int>& result) {
    REQUIRE_MESSAGE(result, result.error().message);
    return result.value();
}

} // namespace

TEST_SUITE("real-wine") {
    TEST_CASE_FIXTURE(Fixture, "a program gets its arguments, environment and directory") {
        CHECK(status(run({"show", "a b", "d\xc3\xa9j\xc3\xa0", "\"q\""},
                         {std::nullopt, {{"PROBE", "x y"}}})) == 0);
        CAPTURE(printed());
        CHECK(hasPrinted("argument [a b]"));
        CHECK(hasPrinted("argument [\"q\"]"));
        CHECK(hasPrinted("PROBE=[x y]"));
        CHECK(hasPrinted("bits 64"));
    }

    TEST_CASE_FIXTURE(Fixture, "the exit status comes back") {
        CHECK(status(run({"exit", "7"})) == 7);
    }

    TEST_CASE_FIXTURE(Fixture, "the prefix does not lead to the home directory") {
        CHECK(status(run({"exit", "0"})) == 0);
        const auto users = root / "prefixes" / "probe" / "pfx" / "drive_c" / "users";
        for (const auto& entry : fs::recursive_directory_iterator(users)) {
            CHECK_MESSAGE(!entry.is_symlink(), entry.path().string());
            CHECK(entry.path().filename() != "private.txt");
        }
        CHECK(fs::exists(root / "Documents" / "private.txt"));
    }

    TEST_CASE_FIXTURE(Fixture, "a game started by a launcher is waited for") {
        const auto file = root / "game dir" / "later.txt";
        CHECK(status(run({"launcher", "later.txt"})) == 3);
        CHECK(fs::exists(file));
    }

    TEST_CASE_FIXTURE(Fixture, "a game that ignores requests is stopped all the same") {
        auto game = std::async(std::launch::async, [&] { return run({"sleep"}); });
        REQUIRE(tests::eventually([&] { return hasPrinted("sleeping"); }, 60s));
        const auto start = std::chrono::steady_clock::now();
        launcher.terminate();
        const auto result = game.get();
        REQUIRE_FALSE(result);
        CHECK(result.error().code == core::ErrorCode::Cancelled);
        CHECK(std::chrono::steady_clock::now() - start < 25s);
    }
}

TEST_SUITE("real-wine-32") {
    TEST_CASE_FIXTURE(Fixture, "a 32-bit program runs") {
        use("probe32.exe");
        CHECK(status(run({"show"})) == 0);
        CHECK(hasPrinted("bits 32"));
    }
}

TEST_SUITE("real-wine-window") {
    TEST_CASE_FIXTURE(Fixture, "a window receives the keyboard and the mouse, then closes") {
        auto game = std::async(std::launch::async, [&] { return run({"window"}); });
        REQUIRE(tests::eventually([&] { return hasPrinted("window ready"); }, 60s));
        const auto tool = [](const std::string& command) {
            return platform::ProcessSupervisor().run(
                {"/bin/sh", {"-c", "xdotool " + command}, platform::currentEnvironment()}, 10s);
        };
        // The window may need a moment before it takes the focus.
        CHECK(tests::eventually(
            [&] {
                (void)tool("mousemove 200 180 click 1");
                return hasPrinted("click");
            },
            20s));
        CHECK(tests::eventually(
            [&] {
                (void)tool("key a");
                return hasPrinted("key 65");
            },
            20s));
        launcher.terminate();
        CHECK(game.get().error().code == core::ErrorCode::Cancelled);
        CAPTURE(printed());
        CHECK(hasPrinted("asked to end"));
    }
}

TEST_SUITE("real-wine-sound") {
    TEST_CASE_FIXTURE(Fixture, "a sound is played to its end") {
        CHECK(status(run({"sound"})) == 0);
        CHECK(hasPrinted("sound played"));
    }
}
