// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Hardware.hpp"

#include <cstdint>
#include <functional>
#include <istream>
#include <optional>
#include <string>
#include <vector>

/// Interpretation of raw system data, kept free of system calls so that it is
/// tested on every development machine.
namespace protonbsd::platform {

struct PciNames {
    std::optional<std::string> vendor;
    std::optional<std::string> device;
};

/// Looks a device up in a pci.ids database (/usr/share/misc/pci_vendors).
[[nodiscard]] PciNames findPciNames(std::istream& database, std::uint16_t vendorId,
                                    std::uint16_t deviceId);

/// Reads the device lines of /dev/sndstat.
[[nodiscard]] std::vector<core::AudioDevice> parseSndstat(std::istream& sndstat);

/// `hasKey` tells whether the device can emit an evdev key or button code.
[[nodiscard]] core::InputKind classifyInput(const std::function<bool(unsigned)>& hasKey);

} // namespace protonbsd::platform
