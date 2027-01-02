// SPDX-License-Identifier: Apache-2.0
#include "BuildInfo.hpp"
#include "Platform/Filesystem/ModuleDirectory.hpp"
#include "Platform/Hardware/HardwareProbe.hpp"
#include "Tools/CLI/Cli.hpp"

#include <exception>
#include <iostream>

namespace {

using namespace protonbsd;

/// The Core takes part in dependency resolution like any other module.
core::Result<core::ModuleManifest> coreManifest() {
    return core::parseModuleManifest(build::coreManifest, "built-in core manifest");
}

int start(const std::vector<std::string>& arguments) {
    auto paths = platform::resolvePaths(platform::processEnvironment);
    if (!paths) {
        std::cerr << "protonbsd: " << paths.error().message << '\n';
        return cli::exitFailure;
    }
    auto discovered = platform::discoverModules(paths.value().modules);
    auto core = coreManifest();
    if (!core) {
        std::cerr << "protonbsd: " << core.error().message << '\n';
        return cli::exitFailure;
    }
    discovered.manifests.push_back(std::move(core).value());

    // Composition root: the only place that will name concrete backends, with
    // runtimes.registerBackend(...).
    const application::RuntimeManager runtimes(
        core::resolveModules(std::move(discovered.manifests), {build::hostPlatform}));
    const auto hardware = platform::createHardwareProbe();
    return cli::run(arguments,
                    {std::move(paths).value(), *hardware, runtimes, std::move(discovered.invalid)},
                    std::cout, std::cerr);
}

} // namespace

int main(int argc, char** argv) {
    try {
        return start({argv + (argc > 0 ? 1 : 0), argv + argc});
    } catch (const std::exception& exception) {
        std::cerr << "protonbsd: " << exception.what() << '\n';
        return protonbsd::cli::exitFailure;
    }
}
