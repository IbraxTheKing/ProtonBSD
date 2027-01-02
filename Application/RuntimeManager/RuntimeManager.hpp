// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Contracts/IExecutionBackend.hpp"
#include "Core/Modules/ModuleResolver.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace protonbsd::application {

struct SelectedBackend {
    std::string id;
    std::unique_ptr<core::IExecutionBackend> backend; // initialized and validated
};

struct BackendStatus {
    std::string id;
    std::optional<std::string> problem; // empty: ready to run games
};

/// Chooses an execution backend. A backend is usable when its module was
/// activated by the resolver, its implementation is registered here, and it
/// then initializes and validates on this system.
class RuntimeManager {
public:
    using Factory = std::function<std::unique_ptr<core::IExecutionBackend>()>;

    explicit RuntimeManager(core::ModuleResolution modules) : modules_(std::move(modules)) {}

    /// `priority` orders automatic selection; the highest is tried first.
    core::Status registerBackend(const std::string& moduleId, int priority, Factory factory);

    /// With `requested`, only that backend is considered: a silent fallback
    /// would hide why a game behaves differently. Otherwise the best usable one.
    core::Result<SelectedBackend> select(const std::optional<std::string>& requested) const;

    /// Starts every registered backend to see whether it is usable here.
    [[nodiscard]] std::vector<BackendStatus> examine() const;

    [[nodiscard]] const core::ModuleResolution& modules() const { return modules_; }

private:
    struct Registration {
        int priority;
        Factory factory;
    };

    core::Result<SelectedBackend> start(const std::string& id) const;

    core::ModuleResolution modules_;
    std::map<std::string, Registration> registrations_;
};

} // namespace protonbsd::application
