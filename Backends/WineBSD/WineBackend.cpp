// SPDX-License-Identifier: Apache-2.0
#include "Backends/WineBSD/WineBackend.hpp"

#include "Backends/WineBSD/WinePrefix.hpp"
#include "Platform/Filesystem/Files.hpp"

#include <array>
#include <cstdlib>
#include <system_error>

#include <unistd.h>

namespace protonbsd::winebsd {
namespace fs = std::filesystem;
using core::Error;
using core::ErrorCode;
using namespace std::chrono_literals;

namespace {

Error stopped() { return {ErrorCode::Cancelled, "stopped"}; }

/// Puts `overrides` in front of those already present, which win in Wine
/// when both name the same library.
void addDllOverrides(std::map<std::string, std::string>& environment,
                     const std::string& overrides) {
    auto& value = environment["WINEDLLOVERRIDES"];
    value = value.empty() ? overrides : overrides + ";" + value;
}

/// First line of `wine --version`, such as "wine-11.0".
core::Result<std::string> queryVersion(const WineInstallation& installation,
                                       const std::map<std::string, std::string>& environment) {
    std::error_code error;
    auto path = (fs::temp_directory_path(error) / "protonbsd-XXXXXX").string();
    const int fd = ::mkstemp(path.data());
    if (fd < 0)
        return Error{ErrorCode::Io, path + ": cannot be created"};
    ::close(fd);
    platform::ProcessSupervisor supervisor;
    const auto status =
        supervisor.run({installation.wine(), {"--version"}, environment, {}, path}, 20s);
    const auto output = platform::readFile(path);
    fs::remove(path, error);
    if (!status)
        return status.error();
    if (!output)
        return output.error();

    // Launcher scripts may print warnings around the version.
    const auto& text = output.value();
    const auto start = text.starts_with("wine-") ? 0 : text.find("\nwine-");
    if (status.value() != 0 || start == std::string::npos)
        return Error{ErrorCode::Unavailable, installation.wine().string() +
                                                 " does not work (exit status " +
                                                 std::to_string(status.value()) + "): " + text};
    const auto line = text.substr(text.find("wine-", start));
    return line.substr(0, line.find('\n'));
}

} // namespace

core::Status WineBackend::initialize() {
    auto found = findWine(options_.wineRoot);
    if (!found)
        return found.error();
    installation_ = std::move(found).value();
    // These would redirect our Wine to the files of another one.
    for (const char* name : {"WINELOADER", "WINESERVER", "WINEDLLPATH", "WINEARCH"})
        options_.environment.erase(name);
    return core::success();
}

core::Status WineBackend::validate() {
    auto version = queryVersion(*installation_, options_.environment);
    if (!version)
        return version.error();
    version_ = std::move(version).value();
    return core::success();
}

std::map<std::string, std::string>
WineBackend::wineEnvironment(const core::LaunchContext& context) const {
    auto environment = options_.environment;
    environment.emplace("WINEDEBUG", "fixme-all"); // errors only, unless the user asks for more
    for (const auto& [name, value] : context.environment)
        environment.insert_or_assign(name, value);
    environment["WINEPREFIX"] = WinePrefix(context.prefix.path).winePath().string();
    // Would add the menu entries and file associations of games to the desktop.
    addDllOverrides(environment, "winemenubuilder.exe=");
    return environment;
}

core::Result<int> WineBackend::runTool(const core::LaunchContext& context, const fs::path& program,
                                       const std::vector<std::string>& arguments,
                                       std::chrono::milliseconds timeout) const {
    platform::ProcessSupervisor supervisor;
    return supervisor.run(
        {program, arguments, wineEnvironment(context), context.prefix.path, context.output},
        timeout);
}

core::Status WineBackend::boot(const core::LaunchContext& context, bool update) {
    auto environment = wineEnvironment(context);
    // Without this, a window offers to download Mono and Gecko, and waits.
    addDllOverrides(environment, "mscoree,mshtml=");
    const auto status = supervisor_.run({installation_->wine(),
                                         {"wineboot", update ? "--update" : "--init"},
                                         std::move(environment),
                                         context.prefix.path,
                                         context.output},
                                        5min);
    if (stopping_)
        return stopped();
    if (!status)
        return status.error();
    if (status.value() != 0)
        return Error{ErrorCode::Io,
                     "wineboot failed with exit status " + std::to_string(status.value())};
    // The registry reaches the disk when the server of the prefix exits.
    const auto flushed = runTool(context, installation_->server(), {"--wait"}, 1min);
    if (stopping_)
        return stopped();
    return flushed ? core::success() : core::Status(flushed.error());
}

core::Status WineBackend::prepare(const core::LaunchContext& context) {
    std::error_code error;
    if (!fs::is_regular_file(context.game.executable, error))
        return Error{ErrorCode::NotFound,
                     context.game.executable.string() + ": the program does not exist"};
    return WinePrefix(context.prefix.path)
        .prepare(
            version_,
            [&](WinePrefix::Action action) {
                return boot(context, action == WinePrefix::Action::Update);
            },
            [&] { return stopping_.load(); });
}

core::Result<int> WineBackend::launch(const core::LaunchContext& context) {
    std::vector<std::string> arguments{context.game.executable.string()};
    arguments.insert(arguments.end(), context.arguments.begin(), context.arguments.end());
    launched_ = true;
    if (stopping_)
        return stopped();
    const auto status =
        supervisor_.run({installation_->wine(), std::move(arguments), wineEnvironment(context),
                         context.game.executable.parent_path(), context.output});
    if (status && !stopping_) {
        // A launcher may end before the game it started: wait for the prefix.
        platform::ProcessSupervisor server;
        (void)server.run({installation_->server(),
                          {"--wait"},
                          wineEnvironment(context),
                          context.prefix.path,
                          context.output});
    }
    launched_ = false;
    return stopping_ ? core::Result<int>(stopped()) : status;
}

void WineBackend::terminate(const core::LaunchContext& context) {
    stopping_ = true;
    // First as Windows does when a session ends, which lets a game save.
    if (launched_)
        (void)runTool(context, installation_->wine(), {"wineboot", "--end-session"}, 10s);
    // Then for good: the server ends every process of the prefix, writes the
    // registry and exits.
    (void)runTool(context, installation_->server(), {"--kill"}, 10s);
    supervisor_.kill();
}

core::Diagnostics WineBackend::collectDiagnostics(const core::LaunchContext& context) {
    core::Diagnostics diagnostics;
    diagnostics.facts = {{"wine.version", version_},
                         {"wine.root", installation_ ? installation_->root.string() : ""},
                         {"prefix", WinePrefix(context.prefix.path).winePath().string()}};
    if (!context.output.empty())
        diagnostics.facts.emplace("output", context.output.string());
    return diagnostics;
}

} // namespace protonbsd::winebsd
