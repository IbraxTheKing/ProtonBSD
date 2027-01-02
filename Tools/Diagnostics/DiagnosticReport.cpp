// SPDX-License-Identifier: Apache-2.0
#include "Tools/Diagnostics/DiagnosticReport.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <sstream>

namespace protonbsd::diagnostics {
namespace {

using core::Gpu;
using Json = nlohmann::ordered_json;

const char* toString(CheckStatus status) {
    switch (status) {
    case CheckStatus::Ok: return "ok";
    case CheckStatus::Warning: return "warning";
    case CheckStatus::Failure: return "failure";
    }
    return "failure";
}

Check checkPlatform(const core::OperatingSystem& os) {
    const auto found = os.name + " " + os.release + " " + os.architecture;
    if (os.name == "FreeBSD" && os.architecture == "amd64")
        return {"platform", CheckStatus::Ok, found, ""};
    return {"platform", CheckStatus::Failure, found + " is not supported",
            "ProtonBSD needs FreeBSD on amd64."};
}

Check checkGraphics(const std::vector<Gpu>& gpus) {
    if (gpus.empty())
        return {"graphics-driver", CheckStatus::Failure, "no graphics adapter was found", ""};
    for (const auto& gpu : gpus)
        if (gpu.driver)
            return {"graphics-driver", CheckStatus::Ok, gpu.name + " uses " + *gpu.driver, ""};

    const auto& gpu = gpus.front();
    std::string advice = "Install a graphics driver for this adapter.";
    if (gpu.vendorId == 0x10de)
        advice = "Install the nvidia-driver package and load nvidia-modeset (kld_list in rc.conf).";
    else if (gpu.vendorId == 0x1002)
        advice = "Install the drm-kmod package and load amdgpu (kld_list in rc.conf).";
    else if (gpu.vendorId == 0x8086)
        advice = "Install the drm-kmod package and load i915kms (kld_list in rc.conf).";
    return {"graphics-driver", CheckStatus::Failure, gpu.name + " has no graphics driver attached",
            advice};
}

Check checkVulkan(const core::PlatformSoftware& software) {
    if (!software.vulkanLoader)
        return {"vulkan", CheckStatus::Failure, "the Vulkan loader is not installed",
                "Install the vulkan-loader package."};
    if (software.vulkanDrivers.empty())
        return {"vulkan", CheckStatus::Failure, "no Vulkan driver is installed",
                "Install nvidia-driver (NVIDIA) or mesa-dri (AMD, Intel)."};
    // Files alone do not prove that a device works: that takes a Vulkan instance.
    return {"vulkan", CheckStatus::Ok,
            "loader and " + std::to_string(software.vulkanDrivers.size()) +
                " driver manifest(s) installed (device not tested)",
            ""};
}

Check checkLinuxAbi(const core::PlatformSoftware& software) {
    if (software.linuxAbi)
        return {"linux-abi", CheckStatus::Ok, "Linux ABI active, version " + *software.linuxAbi,
                ""};
    return {"linux-abi", CheckStatus::Warning, "the Linux ABI is not active",
            "Only the Linuxulator and Hybrid backends need it: service linux onestart."};
}

Check checkAudio(const std::vector<core::AudioDevice>& devices) {
    const auto outputs = std::count_if(devices.begin(), devices.end(),
                                       [](const core::AudioDevice& d) { return d.playback; });
    if (outputs > 0)
        return {"audio", CheckStatus::Ok, std::to_string(outputs) + " playback device(s)", ""};
    return {"audio", CheckStatus::Warning, "no playback device was found", ""};
}

Check checkNtSync(const core::PlatformSoftware& software) {
    if (software.ntSync)
        return {"ntsync", CheckStatus::Ok, "kernel synchronization for Windows is available", ""};
    return {"ntsync", CheckStatus::Warning, "/dev/ntsync is missing: games run, but slower",
            "On FreeBSD 15.1 or later: kldload ntsync, and sysrc kld_list+=ntsync to keep it."};
}

Check checkBackends(const std::vector<application::BackendStatus>& backends) {
    std::string ready;
    std::string problems;
    for (const auto& backend : backends) {
        auto& list = backend.problem ? problems : ready;
        list += (list.empty() ? "" : "; ") + backend.problem.value_or(backend.id);
    }
    if (!ready.empty())
        return {"backend", CheckStatus::Ok, "ready: " + ready, ""};
    return {"backend", CheckStatus::Failure, "no execution backend is ready", problems};
}

Check checkModules(const core::ModuleResolution& modules) {
    if (!modules.usable())
        return {"modules", CheckStatus::Failure, "a mandatory module could not be activated", ""};
    return {"modules", CheckStatus::Ok,
            std::to_string(modules.active.size()) + " active, " +
                std::to_string(modules.rejected.size()) + " rejected",
            ""};
}

std::string hexId(std::uint16_t id) {
    std::array<char, 8> text{};
    std::snprintf(text.data(), text.size(), "%04x", static_cast<unsigned>(id));
    return text.data();
}

template <typename T>
Json optionalJson(const std::optional<T>& value) {
    return value ? Json(*value) : Json(nullptr);
}

} // namespace

bool DiagnosticReport::hasFailure() const {
    return std::any_of(checks.begin(), checks.end(),
                       [](const Check& check) { return check.status == CheckStatus::Failure; });
}

DiagnosticReport buildReport(core::HardwareProfile hardware, core::ModuleResolution modules,
                             std::vector<application::BackendStatus> backends) {
    DiagnosticReport report{std::move(hardware), std::move(modules), std::move(backends), {}};
    report.checks = {
        checkPlatform(report.hardware.os),       checkGraphics(report.hardware.gpus),
        checkVulkan(report.hardware.software),   checkAudio(report.hardware.audio),
        checkLinuxAbi(report.hardware.software), checkModules(report.modules),
        checkNtSync(report.hardware.software),   checkBackends(report.backends),
    };
    return report;
}

std::string renderText(const DiagnosticReport& report) {
    std::ostringstream out;
    const auto& hardware = report.hardware;
    out << "System\n"
        << "  OS       " << hardware.os.name << ' ' << hardware.os.release << ' '
        << hardware.os.architecture << '\n'
        << "  CPU      " << hardware.cpu.model << " (" << hardware.cpu.logicalCores << " threads)\n"
        << "  Memory   " << hardware.memoryBytes / (1024 * 1024) << " MiB\n";
    for (const auto& gpu : hardware.gpus) {
        out << "  GPU      " << gpu.vendor << ' ' << gpu.name << " [" << hexId(gpu.vendorId) << ':'
            << hexId(gpu.deviceId) << "] at " << gpu.busAddress << ", driver "
            << gpu.driver.value_or("none");
        if (gpu.driverVersion)
            out << ' ' << *gpu.driverVersion;
        out << '\n';
    }
    for (const auto& device : hardware.audio)
        out << "  Audio    " << device.description << " (" << device.id << ')'
            << (device.playback ? " playback" : "") << (device.capture ? " capture" : "")
            << (device.isDefault ? " default" : "") << '\n';
    for (const auto& device : hardware.inputs)
        out << "  Input    " << device.name << " (" << device.id << "), " << toString(device.kind)
            << '\n';

    out << "\nChecks\n";
    for (const auto& check : report.checks) {
        const char* label = check.status == CheckStatus::Ok        ? "ok  "
                            : check.status == CheckStatus::Warning ? "warn"
                                                                   : "FAIL";
        out << "  [" << label << "] " << check.id << ": " << check.summary << '\n';
        if (!check.advice.empty())
            out << "         " << check.advice << '\n';
    }

    if (!report.modules.rejected.empty())
        out << "\nRejected modules\n";
    for (const auto& module : report.modules.rejected)
        out << "  " << module.id << ' ' << module.version << ": " << module.reason << '\n';
    if (!hardware.warnings.empty())
        out << "\nNot detected\n";
    for (const auto& warning : hardware.warnings)
        out << "  " << warning << '\n';
    return out.str();
}

std::string renderJson(const DiagnosticReport& report) {
    const auto& hardware = report.hardware;
    Json gpus = Json::array();
    for (const auto& gpu : hardware.gpus)
        gpus.push_back({{"vendor_id", hexId(gpu.vendorId)},
                        {"device_id", hexId(gpu.deviceId)},
                        {"vendor", gpu.vendor},
                        {"name", gpu.name},
                        {"bus_address", gpu.busAddress},
                        {"driver", optionalJson(gpu.driver)},
                        {"driver_version", optionalJson(gpu.driverVersion)}});
    Json audio = Json::array();
    for (const auto& device : hardware.audio)
        audio.push_back({{"id", device.id},
                         {"description", device.description},
                         {"playback", device.playback},
                         {"capture", device.capture},
                         {"default", device.isDefault}});
    Json inputs = Json::array();
    for (const auto& device : hardware.inputs)
        inputs.push_back(
            {{"id", device.id}, {"name", device.name}, {"kind", toString(device.kind)}});
    Json vulkanDrivers = Json::array();
    for (const auto& path : hardware.software.vulkanDrivers)
        vulkanDrivers.push_back(path.string());
    Json checks = Json::array();
    for (const auto& check : report.checks)
        checks.push_back({{"id", check.id},
                          {"status", toString(check.status)},
                          {"summary", check.summary},
                          {"advice", check.advice}});
    Json active = Json::array();
    for (const auto& module : report.modules.active)
        active.push_back({{"id", module.id},
                          {"version", module.version.toString()},
                          {"type", module.type},
                          {"provides", module.features}});
    Json rejected = Json::array();
    for (const auto& module : report.modules.rejected)
        rejected.push_back(
            {{"id", module.id}, {"version", module.version}, {"reason", module.reason}});

    Json backends = Json::array();
    for (const auto& backend : report.backends)
        backends.push_back({{"id", backend.id}, {"problem", optionalJson(backend.problem)}});

    const auto& loader = hardware.software.vulkanLoader;
    const Json document{
        {"schema", 1},
        {"system",
         {{"os", hardware.os.name},
          {"release", hardware.os.release},
          {"architecture", hardware.os.architecture},
          {"cpu", hardware.cpu.model},
          {"logical_cores", hardware.cpu.logicalCores},
          {"memory_bytes", hardware.memoryBytes}}},
        {"gpus", gpus},
        {"audio", audio},
        {"inputs", inputs},
        {"software",
         {{"vulkan_loader", loader ? Json(loader->string()) : Json(nullptr)},
          {"vulkan_drivers", vulkanDrivers},
          {"linux_abi", optionalJson(hardware.software.linuxAbi)},
          {"ntsync", hardware.software.ntSync}}},
        {"backends", backends},
        {"checks", checks},
        {"modules", {{"active", active}, {"rejected", rejected}}},
        {"warnings", hardware.warnings},
    };
    return document.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
}

} // namespace protonbsd::diagnostics
