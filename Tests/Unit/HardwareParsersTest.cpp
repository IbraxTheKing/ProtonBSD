// SPDX-License-Identifier: Apache-2.0
#include "Platform/Hardware/Parsers.hpp"

#include <doctest/doctest.h>

#include <set>
#include <sstream>

using namespace protonbsd;

TEST_SUITE("hardware-parsers") {
    TEST_CASE("PCI names") {
        const std::string database = "# comment\n"
                                     "1002  Advanced Micro Devices, Inc. [AMD/ATI]\n"
                                     "\t2f04  Not this one\n"
                                     "10de  NVIDIA Corporation\n"
                                     "\t2c05  GB203 [GeForce RTX 5070 Ti]\n"
                                     "\t\t2f04 0001  Not a device\n"
                                     "\t2f04  GB205 [GeForce RTX 5070]\n"
                                     "8086  Intel Corporation\n"
                                     "\tffff  Not ours\n";
        const auto find = [&](std::uint16_t vendor, std::uint16_t device) {
            std::istringstream input(database);
            return platform::findPciNames(input, vendor, device);
        };
        CHECK(find(0x10de, 0x2f04).vendor == "NVIDIA Corporation");
        CHECK(find(0x10de, 0x2f04).device == "GB205 [GeForce RTX 5070]");
        CHECK(find(0x10de, 0xffff).vendor == "NVIDIA Corporation");
        CHECK_FALSE(find(0x10de, 0xffff).device);
        CHECK_FALSE(find(0xabcd, 0x2f04).vendor);
    }

    TEST_CASE("sound devices") {
        std::istringstream input("Installed devices:\n"
                                 "pcm0: <NVIDIA (0x00a6) (HDMI/DP 8ch)> (play)\n"
                                 "pcm1: <Realtek ALC1220 (Rear Analog)> (play/rec) default\n"
                                 "pcm2: <USB microphone> (rec)\n"
                                 "pcm3: <Verbose> (1p:2v/0r:0v channels default)\n"
                                 "\tsnddev flags=0x2e2<AUTOVCHAN>\n"
                                 "No devices installed from userspace.\n");
        const auto devices = platform::parseSndstat(input);
        REQUIRE(devices.size() == 4);
        CHECK(devices[0].description == "NVIDIA (0x00a6) (HDMI/DP 8ch)");
        CHECK(devices[0].playback);
        CHECK_FALSE(devices[0].capture);
        CHECK_FALSE(devices[0].isDefault);
        CHECK(devices[1].id == "pcm1");
        CHECK(devices[1].capture);
        CHECK(devices[1].isDefault);
        CHECK_FALSE(devices[2].playback);
        CHECK(devices[3].playback);
        CHECK_FALSE(devices[3].capture);
        CHECK(devices[3].isDefault);
    }

    TEST_CASE("input devices") {
        const auto classify = [](std::set<unsigned> keys) -> std::string {
            return toString(
                platform::classifyInput([&](unsigned code) { return keys.contains(code); }));
        };
        CHECK(classify({28, 30}) == "keyboard");
        CHECK(classify({0x110, 0x111}) == "mouse");
        CHECK(classify({0x110, 0x145, 0x14a}) == "touchpad");
        CHECK(classify({0x130, 0x131}) == "gamepad");
        CHECK(classify({0x120}) == "joystick");
        CHECK(classify({116}) == "other"); // power button
    }
}
