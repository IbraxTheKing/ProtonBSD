// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Game.hpp"
#include "Core/Domain/Prefix.hpp"
#include "Core/Domain/Result.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace protonbsd::core {

/// Everything a backend needs for one launch, already resolved by the
/// application layer: merged settings, final arguments, prefix location.
struct LaunchContext {
    Game game;
    Prefix prefix;
    std::vector<std::string> arguments;
    std::map<std::string, std::string> environment;
    /// File that receives what the program prints; empty: the output of the caller.
    std::filesystem::path output{};
};

struct Diagnostics {
    std::map<std::string, std::string> facts;
    std::vector<std::string> messages;
};

/// Contract of every execution engine.
///
/// Call order: initialize, validate, then per launch prepare, launch and
/// collectDiagnostics. launch blocks until the program ends and returns its
/// exit status. terminate may be called from another thread during prepare and
/// launch. It makes them return with ErrorCode::Cancelled, as it does for any
/// later call, and is harmless when nothing is running.
/// collectDiagnostics is also called after a failed prepare or launch.
class IExecutionBackend {
public:
    virtual ~IExecutionBackend() = default;

    virtual Status initialize() = 0;
    virtual Status validate() = 0;
    virtual Status prepare(const LaunchContext& context) = 0;
    virtual Result<int> launch(const LaunchContext& context) = 0;
    virtual void terminate(const LaunchContext& context) = 0;
    virtual Diagnostics collectDiagnostics(const LaunchContext& context) = 0;
};

} // namespace protonbsd::core
