// SPDX-License-Identifier: Apache-2.0
#include "Application/LaunchManager/LaunchManager.hpp"

#include <exception>

namespace protonbsd::application {

using core::Error;
using core::ErrorCode;
using core::EventLevel;

core::Result<LaunchOutcome> LaunchManager::launch(const LaunchRequest& request) {
    events_.publish({"launch.requested", EventLevel::Info, {{"game", request.gameId}}});
    auto result = [&]() -> core::Result<LaunchOutcome> {
        // A faulty backend must not take the application down with it.
        try {
            return run(request);
        } catch (const std::exception& exception) {
            return Error{ErrorCode::Internal,
                         std::string("unexpected failure: ") + exception.what()};
        }
    }();
    if (result)
        events_.publish({"launch.finished",
                         EventLevel::Info,
                         {{"game", request.gameId},
                          {"backend", result.value().backendId},
                          {"exit_status", std::to_string(result.value().exitStatus)}}});
    else
        events_.publish({"launch.failed",
                         EventLevel::Error,
                         {{"game", request.gameId}, {"reason", result.error().message}}});
    return result;
}

core::Result<LaunchOutcome> LaunchManager::run(const LaunchRequest& request) {
    auto loaded = games_.find(request.gameId);
    if (!loaded)
        return loaded.error();
    const auto game = std::move(loaded).value();
    const auto settings =
        core::mergeSettings(core::mergeSettings(defaults_, game.settings), request.overrides);

    auto selection = runtimes_.select(settings.backend);
    if (!selection)
        return selection.error();
    const auto selected = std::move(selection).value();
    events_.publish(
        {"backend.selected", EventLevel::Info, {{"game", game.id}, {"backend", selected.id}}});

    auto arguments = game.arguments;
    arguments.insert(arguments.end(), request.extraArguments.begin(), request.extraArguments.end());
    const core::LaunchContext context{game,
                                      {game.id, prefixRoot_ / game.id},
                                      std::move(arguments),
                                      settings.environment,
                                      request.output};

    {
        const std::lock_guard lock(mutex_);
        if (cancelled_)
            return Error{ErrorCode::Cancelled, "stopped"};
        runningBackend_ = selected.backend.get();
        runningContext_ = &context;
    }
    // Taking the lock also waits for a terminate in progress, which still uses
    // the backend.
    struct Release {
        LaunchManager& manager;
        ~Release() {
            const std::lock_guard lock(manager.mutex_);
            manager.runningBackend_ = nullptr;
            manager.runningContext_ = nullptr;
        }
    } const release{*this};
    return execute(selected, context);
}

core::Result<LaunchOutcome> LaunchManager::execute(const SelectedBackend& selected,
                                                   const core::LaunchContext& context) {
    auto& backend = *selected.backend;
    const auto& gameId = context.game.id;
    if (const auto status = backend.prepare(context); !status) {
        publishDiagnostics(gameId, backend.collectDiagnostics(context));
        return status.error();
    }
    events_.publish({"launch.prepared",
                     EventLevel::Info,
                     {{"game", gameId}, {"prefix", context.prefix.path.string()}}});

    events_.publish({"launch.started", EventLevel::Info, {{"game", gameId}}});
    const auto exitStatus = backend.launch(context);
    publishDiagnostics(gameId, backend.collectDiagnostics(context));
    if (!exitStatus)
        return exitStatus.error();
    return LaunchOutcome{selected.id, exitStatus.value()};
}

void LaunchManager::terminate() {
    const std::lock_guard lock(mutex_);
    cancelled_ = true;
    if (runningBackend_ != nullptr)
        runningBackend_->terminate(*runningContext_);
}

void LaunchManager::publishDiagnostics(const std::string& gameId,
                                       const core::Diagnostics& diagnostics) const {
    core::Event event{"launch.diagnostics", EventLevel::Info, diagnostics.facts};
    event.fields["game"] = gameId;
    for (std::size_t i = 0; i < diagnostics.messages.size(); ++i)
        event.fields["message." + std::to_string(i)] = diagnostics.messages[i];
    events_.publish(event);
}

} // namespace protonbsd::application
