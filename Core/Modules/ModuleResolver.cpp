// SPDX-License-Identifier: Apache-2.0
#include "Core/Modules/ModuleResolver.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace protonbsd::core {
namespace {

/// Module types, and the contract that each one must implement (if any).
const std::map<std::string, std::string>& requiredInterfaces() {
    static const std::map<std::string, std::string> types{
        {"core", ""},     {"execution-backend", "IExecutionBackend"},
        {"graphics", ""}, {"integration", ""},
        {"runtime", ""},  {"tool", ""},
    };
    return types;
}

const std::set<std::string>& knownInterfaces() {
    static const std::set<std::string> interfaces{"IExecutionBackend", "IHardwareProbe",
                                                  "IGameRepository"};
    return interfaces;
}

bool contains(const std::vector<std::string>& values, const std::string& value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

/// Problems visible from the manifest alone.
std::optional<std::string> findIntrinsicProblem(const ModuleManifest& manifest,
                                                const ModuleHost& host) {
    if (!contains(manifest.platforms, host.platform))
        return "does not support " + host.platform;
    const auto type = requiredInterfaces().find(manifest.type);
    if (type == requiredInterfaces().end())
        return "unknown module type '" + manifest.type + "'";
    for (const auto& interface : manifest.interfaces)
        if (!knownInterfaces().contains(interface))
            return "unknown interface '" + interface + "'";
    if (!type->second.empty() && !contains(manifest.interfaces, type->second))
        return "type '" + manifest.type + "' must implement " + type->second;
    return std::nullopt;
}

} // namespace

bool ModuleResolution::isActive(const std::string& id) const {
    return std::any_of(active.begin(), active.end(),
                       [&](const ModuleManifest& manifest) { return manifest.id == id; });
}

bool ModuleResolution::usable() const {
    return std::all_of(rejected.begin(), rejected.end(), [&](const RejectedModule& module) {
        // An older duplicate of an active module is not a missing module.
        return module.optional || isActive(module.id);
    });
}

ModuleResolution resolveModules(std::vector<ModuleManifest> manifests, const ModuleHost& host) {
    ModuleResolution result;
    const auto reject = [&](const ModuleManifest& manifest, std::string reason) {
        result.rejected.push_back(
            {manifest.id, manifest.version.toString(), manifest.optional, std::move(reason)});
    };

    // Newest first, so that the first usable version of each id is the one kept.
    std::stable_sort(manifests.begin(), manifests.end(),
                     [](const ModuleManifest& a, const ModuleManifest& b) {
                         return a.id != b.id ? a.id < b.id : a.version > b.version;
                     });

    std::map<std::string, ModuleManifest> candidates;
    for (auto& manifest : manifests) {
        if (const auto problem = findIntrinsicProblem(manifest, host))
            reject(manifest, *problem);
        else if (const auto kept = candidates.find(manifest.id); kept != candidates.end())
            reject(manifest, "superseded by version " + kept->second.version.toString());
        else
            candidates.emplace(manifest.id, std::move(manifest));
    }

    // Removing a module can break those that depend on it, so iterate until stable.
    for (bool changed = true; changed;) {
        changed = false;
        for (auto candidate = candidates.begin(); candidate != candidates.end();) {
            std::string reason;
            for (const auto& [id, constraint] : candidate->second.dependencies) {
                const auto dependency = candidates.find(id);
                if (dependency == candidates.end())
                    reason = "missing dependency " + id + " " + constraint.toString();
                else if (!constraint.isSatisfiedBy(dependency->second.version))
                    reason = "needs " + id + " " + constraint.toString() + ", found " +
                             dependency->second.version.toString();
                if (!reason.empty())
                    break;
            }
            if (reason.empty()) {
                ++candidate;
                continue;
            }
            reject(candidate->second, std::move(reason));
            candidate = candidates.erase(candidate);
            changed = true;
        }
    }

    // Activate every module whose dependencies are active, until none is left.
    std::set<std::string> activated;
    for (bool changed = true; changed;) {
        changed = false;
        for (auto candidate = candidates.begin(); candidate != candidates.end();) {
            const auto& dependencies = candidate->second.dependencies;
            const bool ready =
                std::all_of(dependencies.begin(), dependencies.end(),
                            [&](const auto& entry) { return activated.contains(entry.first); });
            if (!ready) {
                ++candidate;
                continue;
            }
            activated.insert(candidate->first);
            result.active.push_back(std::move(candidate->second));
            candidate = candidates.erase(candidate);
            changed = true;
        }
    }
    for (const auto& [id, manifest] : candidates)
        reject(manifest, "part of, or dependent on, a dependency cycle");
    return result;
}

} // namespace protonbsd::core
