// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Application/RuntimeManager/RuntimeManager.hpp"
#include "Core/Contracts/IHardwareProbe.hpp"
#include "Platform/Filesystem/Paths.hpp"

#include <iosfwd>
#include <string>
#include <vector>

namespace protonbsd::cli {

/// Exit statuses; `run` otherwise returns the exit status of the game.
inline constexpr int exitSuccess = 0;
inline constexpr int exitFailure = 1;
inline constexpr int exitUsage = 2;
inline constexpr int exitUnavailable = 69; // EX_UNAVAILABLE of sysexits(3)
inline constexpr int exitStopped = 130;    // as a shell reports Ctrl-C

/// What the command line works with. main() gives the real services, the
/// tests give substitutes.
struct Services {
    platform::Paths paths;
    core::IHardwareProbe& hardware;
    const application::RuntimeManager& runtimes;
    std::vector<core::Error> moduleErrors; // manifests that could not be read
};

/// `arguments` excludes the program name.
int run(const std::vector<std::string>& arguments, const Services& services, std::ostream& out,
        std::ostream& err);

} // namespace protonbsd::cli
