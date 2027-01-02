// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/ModuleDirectory.hpp"

#include "Platform/Filesystem/Files.hpp"

#include <algorithm>
#include <system_error>

namespace protonbsd::platform {
namespace fs = std::filesystem;

DiscoveredModules discoverModules(const fs::path& directory) {
    DiscoveredModules result;
    std::error_code error;
    std::vector<fs::path> files;
    fs::directory_iterator entries(directory, error);
    if (error == std::errc::no_such_file_or_directory)
        return result; // no module is installed
    for (; !error && entries != fs::directory_iterator(); entries.increment(error))
        if (entries->path().extension() == ".json")
            files.push_back(entries->path());
    if (error)
        result.invalid.push_back(
            {core::ErrorCode::Io, directory.string() + ": " + error.message()});

    std::sort(files.begin(), files.end());
    for (const auto& file : files) {
        const auto content = readTrustedFile(file);
        if (!content) {
            result.invalid.push_back(content.error());
            continue;
        }
        auto manifest = core::parseModuleManifest(content.value(), file.string());
        if (manifest)
            result.manifests.push_back(std::move(manifest).value());
        else
            result.invalid.push_back(manifest.error());
    }
    return result;
}

} // namespace protonbsd::platform
