// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Contracts/IExecutionBackend.hpp"
#include "Core/Contracts/IHardwareProbe.hpp"
#include "Core/Modules/ModuleResolver.hpp"

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>

namespace protonbsd::tests {

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        auto pattern = (std::filesystem::temp_directory_path() / "protonbsd-XXXXXX").string();
        if (::mkdtemp(pattern.data()) == nullptr)
            throw std::runtime_error("mkdtemp failed");
        path_ = std::filesystem::canonical(pattern);
    }
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

inline void write(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << content;
}

/// Manifest of an execution backend for the platform "test".
inline core::ModuleManifest backendManifest(const std::string& id) {
    core::ModuleManifest manifest;
    manifest.id = id;
    manifest.version = {1, 0, 0, {}};
    manifest.type = "execution-backend";
    manifest.platforms = {"test"};
    manifest.interfaces = {"IExecutionBackend"};
    return manifest;
}

/// A backend whose every step can be replaced.
struct FakeBackend final : core::IExecutionBackend {
    std::function<core::Status()> onInitialize = core::success;
    std::function<core::Status()> onValidate = core::success;
    std::function<core::Status(const core::LaunchContext&)> onPrepare =
        [](const core::LaunchContext&) { return core::success(); };
    std::function<core::Result<int>(const core::LaunchContext&)> onLaunch =
        [](const core::LaunchContext&) { return core::Result<int>(0); };

    core::Status initialize() override { return onInitialize(); }
    core::Status validate() override { return onValidate(); }
    core::Status prepare(const core::LaunchContext& context) override { return onPrepare(context); }
    core::Result<int> launch(const core::LaunchContext& context) override {
        return onLaunch(context);
    }
    void terminate(const core::LaunchContext&) override {}
    core::Diagnostics collectDiagnostics(const core::LaunchContext&) override {
        return {{{"engine", "fake"}}, {"collected"}};
    }
};

struct FakeHardwareProbe final : core::IHardwareProbe {
    core::HardwareProfile profile;
    core::Result<core::HardwareProfile> probe() override { return profile; }
};

} // namespace protonbsd::tests
