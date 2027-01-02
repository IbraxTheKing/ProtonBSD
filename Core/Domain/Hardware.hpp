// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace protonbsd::core {

struct OperatingSystem {
    std::string name;
    std::string release;
    std::string architecture;
};

struct Cpu {
    std::string model;
    unsigned logicalCores{0};
};

struct Gpu {
    std::uint16_t vendorId{0};
    std::uint16_t deviceId{0};
    std::string vendor;
    std::string name;
    std::string busAddress;
    std::optional<std::string> driver; // empty: no graphics driver is attached
    std::optional<std::string> driverVersion;
};

struct AudioDevice {
    std::string id;
    std::string description;
    bool playback{false};
    bool capture{false};
    bool isDefault{false};
};

enum class InputKind { Keyboard, Mouse, Touchpad, Gamepad, Joystick, Other };

struct InputDevice {
    std::string id;
    std::string name;
    InputKind kind{InputKind::Other};
};

/// System software that decides which backends can work here.
struct PlatformSoftware {
    std::optional<std::filesystem::path> vulkanLoader;
    std::vector<std::filesystem::path> vulkanDrivers; // driver manifests (ICD)
    std::optional<std::string> linuxAbi;              // emulated Linux release, when active
    bool ntSync{false};                               // kernel support for Windows synchronization
};

struct HardwareProfile {
    OperatingSystem os;
    Cpu cpu;
    std::uint64_t memoryBytes{0};
    std::vector<Gpu> gpus;
    std::vector<AudioDevice> audio;
    std::vector<InputDevice> inputs;
    PlatformSoftware software;
    std::vector<std::string> warnings; // what could not be read, and why
};

[[nodiscard]] constexpr const char* toString(InputKind kind) noexcept {
    switch (kind) {
    case InputKind::Keyboard: return "keyboard";
    case InputKind::Mouse: return "mouse";
    case InputKind::Touchpad: return "touchpad";
    case InputKind::Gamepad: return "gamepad";
    case InputKind::Joystick: return "joystick";
    case InputKind::Other: return "other";
    }
    return "other";
}

} // namespace protonbsd::core
