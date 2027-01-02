// SPDX-License-Identifier: Apache-2.0
#include "Tools/CLI/Arguments.hpp"

namespace protonbsd::cli {

const std::string* Arguments::value(const std::string& option) const {
    const auto found = values.find(option);
    return found == values.end() ? nullptr : &found->second.back();
}

std::vector<std::string> Arguments::all(const std::string& option) const {
    const auto found = values.find(option);
    return found == values.end() ? std::vector<std::string>{} : found->second;
}

core::Result<Arguments> parseArguments(const std::vector<std::string>& arguments,
                                       const OptionSpec& spec) {
    const auto usage = [](const std::string& message) {
        return core::Error{core::ErrorCode::InvalidArgument, message};
    };
    Arguments parsed;
    for (auto argument = arguments.begin(); argument != arguments.end(); ++argument) {
        if (*argument == "--") {
            parsed.passthrough.assign(argument + 1, arguments.end());
            break;
        }
        if (!argument->starts_with('-')) {
            parsed.positional.push_back(*argument);
            continue;
        }
        const auto equals = argument->find('=');
        const auto name = argument->substr(0, equals);
        if (spec.flags.contains(name)) {
            if (equals != std::string::npos)
                return usage("option " + name + " takes no value");
            parsed.flags.insert(name);
        } else if (spec.values.contains(name)) {
            if (equals != std::string::npos)
                parsed.values[name].push_back(argument->substr(equals + 1));
            else if (argument + 1 != arguments.end())
                parsed.values[name].push_back(*++argument);
            else
                return usage("option " + name + " needs a value");
        } else {
            return usage("unknown option " + name);
        }
    }
    return parsed;
}

} // namespace protonbsd::cli
