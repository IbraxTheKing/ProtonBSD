// SPDX-License-Identifier: Apache-2.0
#include "Backends/WineBSD/WineBackend.hpp"
#include "BuildInfo.hpp"
#include "Platform/Filesystem/ModuleDirectory.hpp"
#include "Platform/Hardware/HardwareProbe.hpp"
#include "Platform/Process/ProcessSupervisor.hpp"
#include "Tools/CLI/Cli.hpp"

#include <exception>
#include <iostream>
#include <memory>

namespace {

using namespace protonbsd;

int start(const std::vector<std::string>& arguments) {
    auto paths = platform::resolvePaths(platform::processEnvironment);
    if (!paths) {
        std::cerr << "protonbsd: " << paths.error().message << '\n';
        return cli::exitFailure;
    }
    auto discovered = platform::discoverModules(paths.value().modules);
    for (const char* text : build::manifests) {
        auto manifest = core::parseModuleManifest(text, "built-in manifest");
        if (!manifest) {
            std::cerr << "protonbsd: " << manifest.error().message << '\n';
            return cli::exitFailure;
        }
        discovered.manifests.push_back(std::move(manifest).value());
    }

    // Composition root: the only place that names concrete backends.
    application::RuntimeManager runtimes(
        core::resolveModules(std::move(discovered.manifests), {build::hostPlatform}));
    const auto registered = runtimes.registerBackend("winebsd", 100, [] {
        winebsd::WineBackend::Options options{std::nullopt, platform::currentEnvironment()};
        if (const auto root = platform::processEnvironment("PROTONBSD_WINE"); root)
            options.wineRoot = *root;
        return std::make_unique<winebsd::WineBackend>(std::move(options));
    });
    if (!registered) {
        std::cerr << "protonbsd: " << registered.error().message << '\n';
        return cli::exitFailure;
    }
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
