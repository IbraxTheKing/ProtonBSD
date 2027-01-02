// SPDX-License-Identifier: Apache-2.0
#include "Tools/CLI/Cli.hpp"
#include "Tests/Support.hpp"

#include <nlohmann/json.hpp>

#include <sstream>

using namespace protonbsd;

namespace {

struct Fixture {
    tests::TemporaryDirectory directory;
    tests::FakeHardwareProbe hardware;
    application::RuntimeManager runtimes{
        core::resolveModules({tests::backendManifest("fake")}, {"test"})};
    platform::Paths paths{directory.path() / "system.toml", directory.path() / "user.toml",
                          directory.path() / "games",       directory.path() / "prefixes",
                          directory.path() / "logs",        directory.path() / "modules"};
    std::string executable = (directory.path() / "demo.exe").string();
    std::string output;
    std::string errors;

    Fixture() { tests::write(executable, "MZ"); }

    int run(const std::vector<std::string>& arguments) {
        std::ostringstream out;
        std::ostringstream err;
        const int status = cli::run(arguments, {paths, hardware, runtimes, {}}, out, err);
        output = out.str();
        errors = err.str();
        return status;
    }

    void installBackend(std::function<core::Result<int>(const core::LaunchContext&)> onLaunch) {
        REQUIRE(runtimes.registerBackend("fake", 0, [onLaunch] {
            auto backend = std::make_unique<tests::FakeBackend>();
            backend->onLaunch = onLaunch;
            return backend;
        }));
    }
};

} // namespace

TEST_SUITE("cli") {
    TEST_CASE_FIXTURE(Fixture, "usage errors") {
        CHECK(run({}) == cli::exitUsage);
        CHECK(run({"nonsense"}) == cli::exitUsage);
        CHECK(run({"list", "--nonsense"}) == cli::exitUsage);
        CHECK(run({"list", "extra"}) == cli::exitUsage);
        CHECK(run({"list", "--json=1"}) == cli::exitUsage);
        CHECK(run({"run"}) == cli::exitUsage);
        CHECK(run({"run", "../etc"}) == cli::exitUsage);
        CHECK(run({"add", "demo"}) == cli::exitUsage);
        CHECK(run({"add", "demo", "--exe"}) == cli::exitUsage);
        CHECK(run({"configure", "demo", "--env", "1=2"}) == cli::exitUsage);
        CHECK(run({"list", "--", "x"}) == cli::exitUsage);
        CHECK(output.empty());
        CHECK(run({"--help"}) == cli::exitSuccess);
    }

    TEST_CASE_FIXTURE(Fixture, "commands planned for later say so") {
        CHECK(run({"install"}) == cli::exitUnavailable);
        CHECK(run({"update"}) == cli::exitUnavailable);
    }

    TEST_CASE_FIXTURE(Fixture, "the life of a game") {
        CHECK(run({"list"}) == cli::exitSuccess);
        CHECK(run({"add", "demo", "--exe", directory.path() / "none.exe"}) == cli::exitFailure);
        REQUIRE(run({"add", "demo", "--exe=" + executable, "--name", "My demo", "--", "-w"}) == 0);
        CHECK(run({"add", "demo", "--exe", executable}) == cli::exitFailure);

        REQUIRE(run({"configure", "demo", "--backend", "fake", "--env", "A=1=2"}) == 0);
        REQUIRE(run({"list", "--json"}) == 0);
        const auto games = nlohmann::json::parse(output);
        REQUIRE(games.size() == 1);
        CHECK(games[0]["name"] == "My demo");
        CHECK(games[0]["backend"] == "fake");

        core::LaunchContext received;
        installBackend([&](const core::LaunchContext& context) {
            received = context;
            return core::Result<int>(42);
        });
        tests::write(paths.userConfig, "schema = 1\n[settings.environment]\nU = 'user'\n");
        CHECK(run({"run", "demo", "--", "--flag"}) == 42);
        CHECK(received.arguments == std::vector<std::string>{"-w", "--flag"});
        CHECK(received.environment ==
              std::map<std::string, std::string>{{"A", "1=2"}, {"U", "user"}});

        REQUIRE(run({"logs", "demo"}) == 0);
        CHECK(output.find("launch.finished") != std::string::npos);

        REQUIRE(run({"configure", "demo", "--no-backend", "--unset-env", "A"}) == 0);
        CHECK(output.find("settings") == std::string::npos);
        CHECK(run({"remove", "demo"}) == 0);
        CHECK(run({"run", "demo"}) == cli::exitFailure);
    }

    TEST_CASE_FIXTURE(Fixture, "without a backend, run explains itself and logs it") {
        REQUIRE(run({"add", "demo", "--exe", executable}) == 0);
        CHECK(run({"run", "demo"}) == cli::exitUnavailable);
        CHECK(errors.find("no execution backend is available") != std::string::npos);
        REQUIRE(run({"logs", "demo"}) == 0);
        CHECK(output.find("launch.failed") != std::string::npos);
    }

    TEST_CASE_FIXTURE(Fixture, "a broken user configuration stops the launch") {
        REQUIRE(run({"add", "demo", "--exe", executable}) == 0);
        tests::write(paths.userConfig, "schema = 1\ntypo = 1\n");
        CHECK(run({"run", "demo"}) == cli::exitFailure);
        CHECK(errors.find("unknown key 'typo'") != std::string::npos);
    }

    TEST_CASE_FIXTURE(Fixture, "diagnose reports the detected hardware") {
        hardware.profile.os = {"FreeBSD", "15.2-RELEASE", "amd64"};
        CHECK(run({"diagnose"}) == cli::exitFailure); // no graphics adapter
        CHECK(output.find("FreeBSD 15.2-RELEASE amd64") != std::string::npos);
        run({"diagnose", "--json"});
        CHECK(nlohmann::json::parse(output)["system"]["release"] == "15.2-RELEASE");
    }
}
