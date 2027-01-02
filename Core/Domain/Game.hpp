// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Configuration/Settings.hpp"
#include "Core/Domain/Result.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace protonbsd::core {

struct Game {
    std::string id;
    std::string name;
    std::filesystem::path executable; // absolute host path of the Windows program
    std::vector<std::string> arguments;
    Settings settings;

    bool operator==(const Game&) const = default;
};

[[nodiscard]] Status validateGame(const Game& game);

} // namespace protonbsd::core
