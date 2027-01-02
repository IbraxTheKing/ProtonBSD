// SPDX-License-Identifier: Apache-2.0
#include "Platform/Hardware/Parsers.hpp"

#include <charconv>
#include <regex>
#include <string_view>

namespace protonbsd::platform {
namespace {

std::optional<std::uint16_t> parseHex4(std::string_view text) {
    std::uint16_t value{};
    if (text.size() < 4)
        return std::nullopt;
    const auto [end, error] = std::from_chars(text.data(), text.data() + 4, value, 16);
    if (error != std::errc{} || end != text.data() + 4)
        return std::nullopt;
    return value;
}

/// The name that follows "<4 hex digits><blanks>".
std::string nameAfterId(std::string_view line) {
    line.remove_prefix(4);
    const auto start = line.find_first_not_of(" \t");
    return start == std::string_view::npos ? std::string() : std::string(line.substr(start));
}

} // namespace

PciNames findPciNames(std::istream& database, std::uint16_t vendorId, std::uint16_t deviceId) {
    // vendor: "10de  Name"; device: one tab; subsystem: two tabs.
    PciNames names;
    for (std::string line; std::getline(database, line);) {
        if (line.empty() || line.front() == '#')
            continue;
        if (line.front() != '\t') {
            if (names.vendor)
                break; // the section of our vendor is over
            if (parseHex4(line) == vendorId)
                names.vendor = nameAfterId(line);
        } else if (names.vendor && line.size() > 1 && line[1] != '\t') {
            const auto device = std::string_view(line).substr(1);
            if (parseHex4(device) == deviceId) {
                names.device = nameAfterId(device);
                break;
            }
        }
    }
    return names;
}

std::vector<core::AudioDevice> parseSndstat(std::istream& sndstat) {
    // "pcm0: <Realtek ALC1220 (Rear Analog)> (play/rec) default", or with
    // hw.snd.verbose, "(1p:2v/1r:1v ...)" in place of "(play/rec)".
    static const std::regex device(R"(^([A-Za-z0-9_./-]+): <(.*)> \(([^)]*)\)(.*)$)");
    static const std::regex playback(R"(play|[1-9][0-9]*p:)");
    static const std::regex capture(R"(rec|[1-9][0-9]*r:)");

    std::vector<core::AudioDevice> devices;
    for (std::string line; std::getline(sndstat, line);) {
        std::smatch match;
        if (!std::regex_match(line, match, device))
            continue;
        const auto capabilities = match[3].str();
        devices.push_back({match[1].str(), match[2].str(),
                           std::regex_search(capabilities, playback),
                           std::regex_search(capabilities, capture),
                           (capabilities + match[4].str()).find("default") != std::string::npos});
    }
    return devices;
}

core::InputKind classifyInput(const std::function<bool(unsigned)>& hasKey) {
    // Codes of the evdev protocol, the same on Linux and FreeBSD.
    constexpr unsigned keyEnter = 28;
    constexpr unsigned keyA = 30;
    constexpr unsigned buttonLeft = 0x110;
    constexpr unsigned buttonJoystick = 0x120;
    constexpr unsigned buttonGamepad = 0x130;
    constexpr unsigned toolFinger = 0x145;

    if (hasKey(toolFinger))
        return core::InputKind::Touchpad;
    if (hasKey(buttonGamepad))
        return core::InputKind::Gamepad;
    if (hasKey(buttonJoystick))
        return core::InputKind::Joystick;
    if (hasKey(buttonLeft))
        return core::InputKind::Mouse;
    if (hasKey(keyA) && hasKey(keyEnter))
        return core::InputKind::Keyboard;
    return core::InputKind::Other;
}

} // namespace protonbsd::platform
