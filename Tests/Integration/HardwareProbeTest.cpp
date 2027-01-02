// SPDX-License-Identifier: Apache-2.0
#include "Platform/Hardware/HardwareProbe.hpp"

#include <doctest/doctest.h>

// Runs the real probe of the machine that executes the tests. What a machine
// contains varies, so only what every FreeBSD system must report is checked.
TEST_SUITE("hardware-probe") {
    TEST_CASE("the real probe answers") {
        const auto profile = protonbsd::platform::createHardwareProbe()->probe();
#ifdef __FreeBSD__
        REQUIRE(profile);
        CHECK(profile.value().os.name == "FreeBSD");
        CHECK(profile.value().os.release.find('.') != std::string::npos);
        CHECK(profile.value().os.architecture == "amd64");
        CHECK(profile.value().cpu.model != "unknown");
        CHECK(profile.value().cpu.logicalCores > 0);
        CHECK(profile.value().memoryBytes > 64ULL * 1024 * 1024);
        for (const auto& gpu : profile.value().gpus) {
            CHECK(gpu.vendorId != 0);
            CHECK(gpu.busAddress.starts_with("pci"));
        }
        for (const auto& warning : profile.value().warnings)
            MESSAGE(warning);
#else
        REQUIRE_FALSE(profile);
        CHECK(profile.error().code == protonbsd::core::ErrorCode::Unavailable);
#endif
    }
}
