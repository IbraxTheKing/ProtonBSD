// SPDX-License-Identifier: Apache-2.0
#include "Core/Domain/Version.hpp"

#include <doctest/doctest.h>

using namespace protonbsd::core;

namespace {
Version version(const char* text) {
    auto parsed = Version::parse(text);
    REQUIRE(parsed);
    return parsed.value();
}
bool satisfies(const char* constraint, const char* text) {
    const auto parsed = VersionConstraint::parse(constraint);
    REQUIRE(parsed);
    return parsed.value().isSatisfiedBy(version(text));
}
} // namespace

TEST_SUITE("version") {
    TEST_CASE("valid versions round-trip") {
        for (const char* text : {"0.0.0", "1.2.3", "10.20.30-rc.1", "1.0.0-alpha-x.7"})
            CHECK(version(text).toString() == text);
        CHECK(version("1.2.3+build.5").toString() == "1.2.3");
    }

    TEST_CASE("malformed versions are refused") {
        for (const char* text : {"", "1", "1.2", "1.2.3.4", "01.2.3", "1.2.x", "v1.2.3", "1.2.3-",
                                 "1.2.3-a..b", "1.2.3-01", "-1.2.3", "4294967296.0.0", " 1.2.3"})
            CHECK_MESSAGE(!Version::parse(text), text);
    }

    TEST_CASE("ordering follows semver.org") {
        const char* ordered[] = {"1.0.0-alpha",  "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta",
                                 "1.0.0-beta.2", "1.0.0-beta.11", "1.0.0-rc.1",       "1.0.0",
                                 "1.0.1",        "1.2.0",         "1.10.0",           "2.0.0"};
        for (std::size_t i = 0; i + 1 < std::size(ordered); ++i)
            CHECK_MESSAGE(version(ordered[i]) < version(ordered[i + 1]), ordered[i]);
    }

    TEST_CASE("constraints") {
        CHECK(satisfies(">=1.0.0", "1.0.0"));
        CHECK_FALSE(satisfies(">=1.0.0", "1.0.0-rc.1"));
        CHECK(satisfies(">=1.0.0, <2.0.0", "1.9.9"));
        CHECK_FALSE(satisfies(">=1.0.0, <2.0.0", "2.0.0"));
        CHECK_FALSE(satisfies(">1.0.0", "1.0.0"));
        CHECK(satisfies("<=1.0.0", "1.0.0"));
        CHECK(satisfies("1.0.0", "1.0.0"));
        CHECK_FALSE(satisfies("=1.0.0", "1.0.1"));
        for (const char* text : {"", ">=", "~1.0.0", ">=1.0.0,", ">=1.0"})
            CHECK_MESSAGE(!VersionConstraint::parse(text), text);
    }
}
