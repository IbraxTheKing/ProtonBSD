// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Game.hpp"
#include "Core/Domain/Result.hpp"

#include <string>
#include <vector>

namespace protonbsd::core {

class IGameRepository {
public:
    virtual ~IGameRepository() = default;

    struct Listing {
        std::vector<Game> games;    // sorted by id
        std::vector<Error> invalid; // unreadable entries do not hide the others
    };

    virtual Result<Listing> list() = 0;
    virtual Result<Game> load(const std::string& id) = 0;
    virtual Status save(const Game& game) = 0; // creates or replaces, atomically
    virtual Status remove(const std::string& id) = 0;
};

} // namespace protonbsd::core
