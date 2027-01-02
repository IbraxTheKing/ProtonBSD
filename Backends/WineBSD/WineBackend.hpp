// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Backends/WineBSD/WineInstallation.hpp"
#include "Core/Contracts/IExecutionBackend.hpp"
#include "Platform/Process/ProcessSupervisor.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace protonbsd::winebsd {

/// Runs games with a Wine built for FreeBSD, by default the one of the
/// wine-proton package.
class WineBackend final : public core::IExecutionBackend {
public:
    struct Options {
        std::optional<std::filesystem::path> wineRoot;  // empty: search the usual places
        std::map<std::string, std::string> environment; // that of the calling process
    };

    explicit WineBackend(Options options) : options_(std::move(options)) {}

    core::Status initialize() override;
    core::Status validate() override;
    core::Status prepare(const core::LaunchContext& context) override;
    core::Result<int> launch(const core::LaunchContext& context) override;
    void terminate(const core::LaunchContext& context) override;
    core::Diagnostics collectDiagnostics(const core::LaunchContext& context) override;

private:
    [[nodiscard]] std::map<std::string, std::string>
    wineEnvironment(const core::LaunchContext& context) const;
    /// Runs a Wine tool on the prefix, outside the supervision of the game.
    core::Result<int> runTool(const core::LaunchContext& context,
                              const std::filesystem::path& program,
                              const std::vector<std::string>& arguments,
                              std::chrono::milliseconds timeout) const;
    core::Status boot(const core::LaunchContext& context, bool update);

    Options options_;
    std::optional<WineInstallation> installation_;
    std::string version_;
    platform::ProcessSupervisor supervisor_; // wineboot, then the game
    std::atomic<bool> stopping_{false};
    std::atomic<bool> launched_{false};
};

} // namespace protonbsd::winebsd
