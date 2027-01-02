// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Contracts/IGameRepository.hpp"

#include <map>
#include <optional>
#include <set>
#include <string>

namespace protonbsd::application {

/// A change to the settings of one game. Everything left empty is kept.
struct SettingsChange {
    std::optional<std::string> backend;
    bool clearBackend{false};
    std::map<std::string, std::string> setEnvironment;
    std::set<std::string> unsetEnvironment;

    [[nodiscard]] bool empty() const;
};

class GameManager {
public:
    explicit GameManager(core::IGameRepository& repository) : repository_(repository) {}

    core::Result<core::IGameRepository::Listing> list() { return repository_.list(); }
    core::Result<core::Game> find(const std::string& id);
    core::Status add(const core::Game& game); // refuses to replace an existing game
    core::Status remove(const std::string& id);
    core::Result<core::Game> configure(const std::string& id, const SettingsChange& change);

private:
    core::IGameRepository& repository_;
};

} // namespace protonbsd::application
