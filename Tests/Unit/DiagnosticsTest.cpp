// SPDX-License-Identifier: Apache-2.0
#include "Tests/Support.hpp"
#include "Tools/Diagnostics/DiagnosticReport.hpp"

#include <nlohmann/json.hpp>

using namespace protonbsd;
using diagnostics::CheckStatus;

namespace {

core::HardwareProfile readyProfile() {
    core::HardwareProfile profile;
    profile.os = {"FreeBSD", "15.2-RELEASE", "amd64"};
    profile.cpu = {"Test CPU", 16};
    profile.memoryBytes = 32ULL << 30U;
    profile.gpus = {{0x10de, 0x2f04, "NVIDIA Corporation", "GB205 [GeForce RTX 5070]", "pci0:1:0:0",
                     "nvidia", "595.1"}};
    profile.audio = {{"pcm0", "Speakers", true, false, true}};
    profile.software.vulkanLoader = "/usr/local/lib/libvulkan.so.1";
    profile.software.vulkanDrivers = {"/usr/local/share/vulkan/icd.d/nvidia_icd.json"};
    profile.software.linuxAbi = "5.15.0";
    profile.software.ntSync = true;
    return profile;
}

core::ModuleResolution withBackend() {
    return core::resolveModules({tests::backendManifest("winebsd")}, {"test"});
}

const std::vector<application::BackendStatus> ready{{"winebsd", std::nullopt}};

diagnostics::Check check(const diagnostics::DiagnosticReport& report, const std::string& id) {
    for (const auto& candidate : report.checks)
        if (candidate.id == id)
            return candidate;
    FAIL("missing check " << id);
    return {};
}

} // namespace

TEST_SUITE("diagnostics") {
    TEST_CASE("a ready system passes everything") {
        const auto report = diagnostics::buildReport(readyProfile(), withBackend(), ready);
        for (const auto& item : report.checks)
            CHECK_MESSAGE(item.status == CheckStatus::Ok, item.id);
    }

    TEST_CASE("an adapter without driver gets advice for its vendor") {
        auto profile = readyProfile();
        profile.gpus.front().driver.reset();
        const auto nvidia = check(diagnostics::buildReport(profile, {}, {}), "graphics-driver");
        CHECK(nvidia.status == CheckStatus::Failure);
        CHECK(nvidia.advice.find("nvidia-driver") != std::string::npos);
        profile.gpus.front().vendorId = 0x1002;
        const auto amd = check(diagnostics::buildReport(profile, {}, {}), "graphics-driver");
        CHECK(amd.advice.find("amdgpu") != std::string::npos);
    }

    TEST_CASE("optional features only warn") {
        auto profile = readyProfile();
        profile.software.linuxAbi.reset();
        profile.software.ntSync = false;
        profile.audio.clear();
        const auto report = diagnostics::buildReport(profile, withBackend(), ready);
        CHECK(check(report, "linux-abi").status == CheckStatus::Warning);
        CHECK(check(report, "audio").status == CheckStatus::Warning);
        CHECK_FALSE(report.hasFailure());
    }

    TEST_CASE("missing essentials fail") {
        const auto report =
            diagnostics::buildReport({}, {}, {{"winebsd", "Wine is not installed"}});
        for (const char* id : {"platform", "graphics-driver", "vulkan", "backend"})
            CHECK_MESSAGE(check(report, id).status == CheckStatus::Failure, id);
        CHECK(report.hasFailure());
        CHECK(check(report, "backend").advice == "Wine is not installed");
    }

    TEST_CASE("the JSON report is valid, even with text that is not UTF-8") {
        auto profile = readyProfile();
        profile.inputs = {{"event0", "bad \xff name", core::InputKind::Gamepad}};
        const auto json = nlohmann::json::parse(
            diagnostics::renderJson(diagnostics::buildReport(profile, withBackend(), ready)));
        CHECK(json["gpus"][0]["device_id"] == "2f04");
        CHECK(json["inputs"][0]["kind"] == "gamepad");
        CHECK(json["modules"]["active"][0]["id"] == "winebsd");
        CHECK(json["checks"].size() == 8);
    }
}
