// SPDX-License-Identifier: Apache-2.0
#include "Core/Modules/ModuleResolver.hpp"

#include <doctest/doctest.h>

#include <algorithm>

using namespace protonbsd::core;

namespace {

ModuleManifest module(const std::string& id, const std::string& version,
                      const std::map<std::string, std::string>& dependencies = {}) {
    std::string text = R"({"id":")" + id + R"(","version":")" + version +
                       R"(","type":"tool","platform":["freebsd-amd64"],"dependencies":{)";
    for (auto entry = dependencies.begin(); entry != dependencies.end(); ++entry)
        text += (entry == dependencies.begin() ? "\"" : ",\"") + entry->first + "\":\"" +
                entry->second + "\"";
    auto manifest = parseModuleManifest(text + "}}", id);
    REQUIRE(manifest);
    return manifest.value();
}

std::string activeIds(const ModuleResolution& resolution) {
    std::string ids;
    for (const auto& manifest : resolution.active)
        ids += manifest.id + "@" + manifest.version.toString() + " ";
    return ids;
}

std::string reasonFor(const ModuleResolution& resolution, const std::string& id) {
    for (const auto& rejected : resolution.rejected)
        if (rejected.id == id)
            return rejected.reason;
    return "not rejected";
}

const ModuleHost host{"freebsd-amd64"};

} // namespace

TEST_SUITE("modules") {
    TEST_CASE("the manifest of the specification is accepted") {
        const auto manifest = parseModuleManifest(R"({
            "id": "winebsd", "version": "1.0.0", "type": "execution-backend",
            "platform": ["freebsd-amd64"], "implements": ["IExecutionBackend"],
            "dependencies": {"protonbsd-core": ">=1.0.0"}
        })",
                                                  "winebsd.json");
        REQUIRE(manifest);
        CHECK(manifest.value().optional);
        const auto resolution =
            resolveModules({manifest.value(), module("protonbsd-core", "1.0.0")}, host);
        CHECK(activeIds(resolution) == "protonbsd-core@1.0.0 winebsd@1.0.0 ");
    }

    TEST_CASE("malformed manifests are refused") {
        for (
            const char* text :
            {"", "[]", "{", "{}", R"({"id":"a"})",
             R"({"id":"../a","version":"1.0.0","type":"tool","platform":["p"]})",
             R"({"id":"a","version":"1","type":"tool","platform":["p"]})",
             R"({"id":"a","version":"1.0.0","type":"tool","platform":[]})",
             R"({"id":"a","version":"1.0.0","type":"tool","platform":[1]})",
             R"({"id":"a","version":"1.0.0","type":"tool","platform":["p"],"typo":1})",
             R"({"id":"a","version":"1.0.0","type":"tool","platform":["p"],"optional":"no"})",
             R"({"id":"a","version":"1.0.0","type":"tool","platform":["p"],"dependencies":{"b":"~1"}})"})
            CHECK_MESSAGE(!parseModuleManifest(text, "t"), text);
    }

    TEST_CASE("dependencies come first, whatever the input order") {
        std::vector<ModuleManifest> manifests{module("a", "1.0.0", {{"b", ">=1.0.0"}}),
                                              module("b", "1.0.0", {{"c", ">=1.0.0"}}),
                                              module("c", "1.0.0")};
        for (int i = 0; i < 6; ++i) {
            CHECK(activeIds(resolveModules(manifests, host)) == "c@1.0.0 b@1.0.0 a@1.0.0 ");
            std::next_permutation(manifests.begin(), manifests.end(),
                                  [](const auto& x, const auto& y) { return x.id < y.id; });
        }
    }

    TEST_CASE("a rejection spreads to dependents") {
        const auto resolution =
            resolveModules({module("a", "1.0.0", {{"b", ">=1.0.0"}}),
                            module("b", "1.0.0", {{"missing", ">=1.0.0"}}), module("c", "1.0.0")},
                           host);
        CHECK(activeIds(resolution) == "c@1.0.0 ");
        CHECK(reasonFor(resolution, "b") == "missing dependency missing >=1.0.0");
        CHECK(reasonFor(resolution, "a") == "missing dependency b >=1.0.0");
    }

    TEST_CASE("unsuitable versions, duplicates and cycles") {
        CHECK(reasonFor(resolveModules(
                            {module("a", "1.0.0", {{"b", ">=2.0.0"}}), module("b", "1.0.0")}, host),
                        "a") == "needs b >=2.0.0, found 1.0.0");

        const auto duplicates = resolveModules(
            {module("a", "1.0.0"), module("a", "1.10.0"), module("a", "1.9.0")}, host);
        CHECK(activeIds(duplicates) == "a@1.10.0 ");
        CHECK(duplicates.rejected.size() == 2);

        const auto cycle =
            resolveModules({module("a", "1.0.0", {{"b", ">=1.0.0"}}),
                            module("b", "1.0.0", {{"a", ">=1.0.0"}}), module("c", "1.0.0")},
                           host);
        CHECK(activeIds(cycle) == "c@1.0.0 ");
        CHECK(cycle.rejected.size() == 2);
    }

    TEST_CASE("platform, type and contracts are validated") {
        auto wrongPlatform = module("a", "1.0.0");
        wrongPlatform.platforms = {"linux-amd64"};
        CHECK(reasonFor(resolveModules({wrongPlatform}, host), "a") ==
              "does not support freebsd-amd64");

        auto wrongType = module("a", "1.0.0");
        wrongType.type = "magic";
        CHECK(reasonFor(resolveModules({wrongType}, host), "a") == "unknown module type 'magic'");

        auto backend = module("a", "1.0.0");
        backend.type = "execution-backend";
        CHECK(reasonFor(resolveModules({backend}, host), "a") ==
              "type 'execution-backend' must implement IExecutionBackend");

        auto unknownInterface = module("a", "1.0.0");
        unknownInterface.interfaces = {"INothing"};
        CHECK(reasonFor(resolveModules({unknownInterface}, host), "a") ==
              "unknown interface 'INothing'");
    }

    TEST_CASE("only a missing mandatory module makes the set unusable") {
        auto manifest = module("a", "1.0.0", {{"missing", ">=1.0.0"}});
        CHECK(resolveModules({manifest}, host).usable());
        manifest.optional = false;
        CHECK_FALSE(resolveModules({manifest}, host).usable());

        auto older = module("b", "1.0.0");
        older.optional = false;
        CHECK(resolveModules({older, module("b", "2.0.0")}, host).usable());
    }
}
