// SPDX-License-Identifier: Apache-2.0
#include "Platform/Hardware/HardwareProbe.hpp"
#include "Platform/Hardware/Parsers.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <system_error>

// clang-format off
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/ioctl.h>
#include <sys/pciio.h>
// clang-format on
#include <fcntl.h>
#include <unistd.h>

namespace protonbsd::platform {
namespace {
namespace fs = std::filesystem;

std::string errorText(int error) { return std::generic_category().message(error); }

std::optional<std::vector<unsigned char>> sysctlBytes(const std::string& name) {
    std::size_t size = 0;
    if (::sysctlbyname(name.c_str(), nullptr, &size, nullptr, 0) != 0)
        return std::nullopt;
    std::vector<unsigned char> value(size);
    if (size != 0 && ::sysctlbyname(name.c_str(), value.data(), &size, nullptr, 0) != 0)
        return std::nullopt;
    value.resize(size);
    return value;
}

std::optional<std::string> sysctlString(const std::string& name) {
    const auto bytes = sysctlBytes(name);
    if (!bytes)
        return std::nullopt;
    return std::string(bytes->begin(), std::find(bytes->begin(), bytes->end(), '\0'));
}

/// Integer sysctls are 32 or 64 bits wide depending on the node.
std::optional<std::uint64_t> sysctlUnsigned(const std::string& name) {
    const auto bytes = sysctlBytes(name);
    if (!bytes || (bytes->size() != 4 && bytes->size() != 8))
        return std::nullopt;
    std::uint64_t value = 0; // amd64 is little-endian
    for (std::size_t i = bytes->size(); i-- > 0;)
        value = value << 8U | (*bytes)[i];
    return value;
}

struct GraphicsDriver {
    std::string name;
    std::optional<std::string> version;
};

/// Every display adapter attaches as vgapciN, even without a real driver.
/// NVIDIA and DRM drivers then attach as children of that device.
std::optional<GraphicsDriver> findGraphicsDriver(const std::string& adapter,
                                                 std::uint16_t vendorId) {
    for (unsigned unit = 0; unit < 16; ++unit) {
        const auto number = std::to_string(unit);
        if (sysctlString("dev.nvidia." + number + ".%parent") == adapter)
            return GraphicsDriver{"nvidia", sysctlString("hw.nvidia.version")};
        if (sysctlString("dev.drmn." + number + ".%parent") == adapter) {
            switch (vendorId) {
            case 0x1002: return GraphicsDriver{"drm (AMD)", std::nullopt};
            case 0x8086: return GraphicsDriver{"drm (Intel)", std::nullopt};
            default: return GraphicsDriver{"drm", std::nullopt};
            }
        }
    }
    return std::nullopt;
}

PciNames lookUpPciNames(std::uint16_t vendorId, std::uint16_t deviceId) {
    PciNames names;
    // The pciids package is more recent than the database of the base system.
    for (const char* path : {"/usr/local/share/pciids/pci.ids", "/usr/share/misc/pci_vendors"}) {
        std::ifstream database(path);
        auto found = findPciNames(database, vendorId, deviceId);
        if (!names.vendor)
            names.vendor = std::move(found.vendor);
        if (!names.device)
            names.device = std::move(found.device);
        if (names.vendor && names.device)
            break;
    }
    return names;
}

core::Gpu describeGpu(const pci_conf& device) {
    core::Gpu gpu;
    gpu.vendorId = device.pc_vendor;
    gpu.deviceId = device.pc_device;
    const auto names = lookUpPciNames(gpu.vendorId, gpu.deviceId);
    gpu.vendor = names.vendor.value_or("unknown vendor");
    gpu.name = names.device.value_or("unknown device");

    std::array<char, 32> address{};
    std::snprintf(
        address.data(), address.size(), "pci%u:%u:%u:%u",
        static_cast<unsigned>(device.pc_sel.pc_domain), static_cast<unsigned>(device.pc_sel.pc_bus),
        static_cast<unsigned>(device.pc_sel.pc_dev), static_cast<unsigned>(device.pc_sel.pc_func));
    gpu.busAddress = address.data();

    if (device.pd_name[0] != '\0') {
        const auto adapter = std::string(device.pd_name) + std::to_string(device.pd_unit);
        if (auto driver = findGraphicsDriver(adapter, gpu.vendorId)) {
            gpu.driver = std::move(driver->name);
            gpu.driverVersion = std::move(driver->version);
        }
    }
    return gpu;
}

std::vector<core::Gpu> probeGpus(std::vector<std::string>& warnings) {
    std::vector<core::Gpu> gpus;
    const int fd = ::open("/dev/pci", O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        warnings.push_back("graphics adapters: /dev/pci: " + errorText(errno));
        return gpus;
    }

    pci_match_conf pattern{};
    pattern.pc_class = 0x03; // display controller
    pattern.flags = PCI_GETCONF_MATCH_CLASS;
    std::array<pci_conf, 32> matches{};
    pci_conf_io request{};
    request.pat_buf_len = sizeof(pattern);
    request.num_patterns = 1;
    request.patterns = &pattern;
    request.match_buf_len = sizeof(matches);
    request.matches = matches.data();

    if (::ioctl(fd, PCIOCGETCONF, &request) != 0)
        warnings.push_back("graphics adapters: PCIOCGETCONF: " + errorText(errno));
    else if (request.status == PCI_GETCONF_ERROR || request.status == PCI_GETCONF_LIST_CHANGED)
        warnings.emplace_back("graphics adapters: the PCI device list could not be read");
    else
        for (std::uint32_t i = 0; i < request.num_matches; ++i)
            gpus.push_back(describeGpu(matches.at(i)));
    ::close(fd);
    return gpus;
}

std::vector<core::AudioDevice> probeAudio(std::vector<std::string>& warnings) {
    std::ifstream sndstat("/dev/sndstat");
    if (!sndstat) {
        warnings.emplace_back("audio: /dev/sndstat cannot be read (is the sound driver loaded?)");
        return {};
    }
    return parseSndstat(sndstat);
}

std::vector<core::InputDevice> probeInputs(std::vector<std::string>& warnings) {
    // The device nodes give the units; the sysctl tree describes them without
    // the privileges that opening the nodes would need.
    std::vector<unsigned> units;
    std::error_code error;
    fs::directory_iterator entries("/dev/input", error);
    for (; !error && entries != fs::directory_iterator(); entries.increment(error)) {
        unsigned unit = 0;
        char trailing = 0;
        if (std::sscanf(entries->path().filename().c_str(), "event%u%c", &unit, &trailing) == 1)
            units.push_back(unit);
    }
    if (error)
        warnings.push_back("input devices: /dev/input: " + error.message());
    std::sort(units.begin(), units.end());

    std::vector<core::InputDevice> devices;
    for (const auto unit : units) {
        const auto node = "kern.evdev.input." + std::to_string(unit);
        const auto keys = sysctlBytes(node + ".key_bits").value_or(std::vector<unsigned char>{});
        const auto hasKey = [&](unsigned code) {
            return code / 8 < keys.size() && ((keys[code / 8] >> (code % 8)) & 1U) != 0;
        };
        devices.push_back({"event" + std::to_string(unit),
                           sysctlString(node + ".name").value_or("unknown device"),
                           classifyInput(hasKey)});
    }
    return devices;
}

core::PlatformSoftware probeSoftware() {
    core::PlatformSoftware software;
    std::error_code error;
    for (const char* path : {"/usr/local/lib/libvulkan.so.1", "/usr/local/lib/libvulkan.so"})
        if (fs::exists(path, error)) {
            software.vulkanLoader = path;
            break;
        }
    for (const char* directory : {"/usr/local/share/vulkan/icd.d", "/usr/local/etc/vulkan/icd.d"}) {
        fs::directory_iterator entries(directory, error);
        for (; !error && entries != fs::directory_iterator(); entries.increment(error))
            if (entries->path().extension() == ".json")
                software.vulkanDrivers.push_back(entries->path());
    }
    std::sort(software.vulkanDrivers.begin(), software.vulkanDrivers.end());
    software.linuxAbi = sysctlString("compat.linux.osrelease"); // exists once linux64 is loaded
    software.ntSync = fs::exists("/dev/ntsync", error);
    return software;
}

class FreeBsdHardwareProbe final : public core::IHardwareProbe {
public:
    core::Result<core::HardwareProfile> probe() override {
        core::HardwareProfile profile;
        profile.os = {sysctlString("kern.ostype").value_or("unknown"),
                      sysctlString("kern.osrelease").value_or("unknown"),
                      sysctlString("hw.machine_arch").value_or("unknown")};
        profile.cpu = {sysctlString("hw.model").value_or("unknown"),
                       static_cast<unsigned>(sysctlUnsigned("hw.ncpu").value_or(0))};
        profile.memoryBytes = sysctlUnsigned("hw.physmem").value_or(0);
        profile.gpus = probeGpus(profile.warnings);
        profile.audio = probeAudio(profile.warnings);
        profile.inputs = probeInputs(profile.warnings);
        profile.software = probeSoftware();
        return profile;
    }
};

} // namespace

std::unique_ptr<core::IHardwareProbe> createHardwareProbe() {
    return std::make_unique<FreeBsdHardwareProbe>();
}

} // namespace protonbsd::platform
