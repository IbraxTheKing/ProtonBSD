// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Application/GameManager/GameManager.hpp"
#include "Application/RuntimeManager/RuntimeManager.hpp"
#include "Core/Configuration/Settings.hpp"
#include "Core/Events/EventBus.hpp"

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace protonbsd::application {

struct LaunchRequest {
    std::string gameId;
    std::vector<std::string> extraArguments; // appended to those of the game
    core::Settings overrides;                // highest precedence, for this launch only
    std::filesystem::path output{};          // see LaunchContext::output
};

struct LaunchOutcome {
    std::string backendId;
    int exitStatus{0};
};

/// Runs one game from request to exit, and publishes every step:
/// launch.requested, backend.selected, launch.prepared, launch.started,
/// launch.diagnostics, then launch.finished or launch.failed.
class LaunchManager {
public:
    LaunchManager(GameManager& games, const RuntimeManager& runtimes, const core::EventBus& events,
                  core::Settings defaults, std::filesystem::path prefixRoot)
        : games_(games), runtimes_(runtimes), events_(events), defaults_(std::move(defaults)),
          prefixRoot_(std::move(prefixRoot)) {}

    core::Result<LaunchOutcome> launch(const LaunchRequest& request);

    /// Stops the current launch, or prevents the next one from starting. Meant
    /// for another thread; returns once the backend has done its part.
    void terminate();

private:
    core::Result<LaunchOutcome> run(const LaunchRequest& request);
    core::Result<LaunchOutcome> execute(const SelectedBackend& selected,
                                        const core::LaunchContext& context);
    void publishDiagnostics(const std::string& gameId, const core::Diagnostics& diagnostics) const;

    GameManager& games_;
    const RuntimeManager& runtimes_;
    const core::EventBus& events_;
    core::Settings defaults_;
    std::filesystem::path prefixRoot_;

    std::mutex mutex_; // guards what follows
    bool cancelled_{false};
    core::IExecutionBackend* runningBackend_{nullptr};
    const core::LaunchContext* runningContext_{nullptr};
};

} // namespace protonbsd::application
