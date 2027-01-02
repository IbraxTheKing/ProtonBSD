// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace protonbsd::cli {

/// Options accepted by one command.
struct OptionSpec {
    std::set<std::string> flags;  // --json
    std::set<std::string> values; // --backend ID, --backend=ID
};

struct Arguments {
    std::vector<std::string> positional;
    std::set<std::string> flags;
    std::map<std::string, std::vector<std::string>> values;
    std::vector<std::string> passthrough; // everything after "--"

    [[nodiscard]] bool has(const std::string& flag) const { return flags.contains(flag); }
    /// The last value given, or nullptr.
    [[nodiscard]] const std::string* value(const std::string& option) const;
    [[nodiscard]] std::vector<std::string> all(const std::string& option) const;
};

[[nodiscard]] core::Result<Arguments> parseArguments(const std::vector<std::string>& arguments,
                                                     const OptionSpec& spec);

} // namespace protonbsd::cli
