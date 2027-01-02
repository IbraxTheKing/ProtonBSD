// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Application/RuntimeManager/RuntimeManager.hpp"
#include "Core/Domain/Hardware.hpp"
#include "Core/Modules/ModuleResolver.hpp"

#include <string>
#include <vector>

namespace protonbsd::diagnostics {

enum class CheckStatus { Ok, Warning, Failure };

struct Check {
    std::string id;
    CheckStatus status{CheckStatus::Ok};
    std::string summary;
    std::string advice; // what the user can do; empty when nothing is needed
};

struct DiagnosticReport {
    core::HardwareProfile hardware;
    core::ModuleResolution modules;
    std::vector<application::BackendStatus> backends;
    std::vector<Check> checks;

    [[nodiscard]] bool hasFailure() const;
};

/// Judges whether this system can run Windows games. Pure function: the same
/// profile always gives the same report.
[[nodiscard]] DiagnosticReport buildReport(core::HardwareProfile hardware,
                                           core::ModuleResolution modules,
                                           std::vector<application::BackendStatus> backends);

[[nodiscard]] std::string renderText(const DiagnosticReport& report);
[[nodiscard]] std::string renderJson(const DiagnosticReport& report);

} // namespace protonbsd::diagnostics
