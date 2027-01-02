// SPDX-License-Identifier: Apache-2.0
#include "Application/RuntimeManager/RuntimeManager.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace protonbsd::application {

using core::Error;
using core::ErrorCode;

core::Status RuntimeManager::registerBackend(const std::string& moduleId, int priority,
                                             Factory factory) {
    if (!registrations_.emplace(moduleId, Registration{priority, std::move(factory)}).second)
        return Error{ErrorCode::AlreadyExists, "backend '" + moduleId + "' is registered twice"};
    return core::success();
}

core::Result<SelectedBackend> RuntimeManager::start(const std::string& id) const {
    if (!modules_.isActive(id)) {
        for (const auto& module : modules_.rejected)
            if (module.id == id)
                return Error{ErrorCode::Unavailable,
                             "backend '" + id + "' was not activated: " + module.reason};
        return Error{ErrorCode::NotFound, "backend '" + id + "' is not installed"};
    }
    const auto registration = registrations_.find(id);
    if (registration == registrations_.end())
        return Error{ErrorCode::Unavailable,
                     "module '" + id + "' has no backend implementation in this build"};

    auto backend = registration->second.factory();
    if (!backend)
        return Error{ErrorCode::Internal, "backend '" + id + "' could not be created"};
    if (const auto status = backend->initialize(); !status)
        return Error{status.error().code, "backend '" + id + "': " + status.error().message};
    if (const auto status = backend->validate(); !status)
        return Error{status.error().code, "backend '" + id + "': " + status.error().message};
    return SelectedBackend{id, std::move(backend)};
}

core::Result<SelectedBackend>
RuntimeManager::select(const std::optional<std::string>& requested) const {
    if (requested)
        return start(*requested);

    std::vector<std::pair<int, std::string>> order;
    for (const auto& [id, registration] : registrations_)
        order.emplace_back(-registration.priority, id); // equal priorities: by id
    std::sort(order.begin(), order.end());

    std::string reasons;
    for (const auto& [priority, id] : order) {
        auto selected = start(id);
        if (selected)
            return selected;
        reasons += "\n  " + selected.error().message;
    }
    return Error{ErrorCode::Unavailable, reasons.empty()
                                             ? "no execution backend is available in this version"
                                             : "no execution backend is usable:" + reasons};
}

std::vector<BackendStatus> RuntimeManager::examine() const {
    std::vector<BackendStatus> statuses;
    for (const auto& [id, registration] : registrations_) {
        const auto started = start(id);
        statuses.push_back({id, started ? std::nullopt : std::optional(started.error().message)});
    }
    return statuses;
}

} // namespace protonbsd::application
