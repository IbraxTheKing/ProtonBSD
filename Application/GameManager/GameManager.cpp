// SPDX-License-Identifier: Apache-2.0
#include "Application/GameManager/GameManager.hpp"

#include "Core/Domain/Identifier.hpp"

namespace protonbsd::application {

using core::Error;
using core::ErrorCode;

bool SettingsChange::empty() const {
    return !backend && !clearBackend && setEnvironment.empty() && unsetEnvironment.empty();
}

core::Result<core::Game> GameManager::find(const std::string& id) {
    if (!core::isValidIdentifier(id))
        return Error{ErrorCode::InvalidArgument, "invalid game id '" + id + "'"};
    return repository_.load(id);
}

core::Status GameManager::add(const core::Game& game) {
    if (auto status = core::validateGame(game); !status)
        return status;
    const auto existing = repository_.load(game.id);
    if (existing)
        return Error{ErrorCode::AlreadyExists, "game '" + game.id + "' already exists"};
    if (existing.error().code != ErrorCode::NotFound)
        return existing.error(); // never overwrite an entry that could not be read
    return repository_.save(game);
}

core::Status GameManager::remove(const std::string& id) {
    if (!core::isValidIdentifier(id))
        return Error{ErrorCode::InvalidArgument, "invalid game id '" + id + "'"};
    return repository_.remove(id);
}

core::Result<core::Game> GameManager::configure(const std::string& id,
                                                const SettingsChange& change) {
    auto loaded = find(id);
    if (!loaded || change.empty())
        return loaded;

    auto game = std::move(loaded).value();
    if (change.clearBackend)
        game.settings.backend.reset();
    if (change.backend)
        game.settings.backend = change.backend;
    for (const auto& name : change.unsetEnvironment)
        game.settings.environment.erase(name);
    for (const auto& [name, value] : change.setEnvironment)
        game.settings.environment.insert_or_assign(name, value);

    if (auto status = core::validateGame(game); !status)
        return status.error();
    if (auto status = repository_.save(game); !status)
        return status.error();
    return game;
}

} // namespace protonbsd::application
