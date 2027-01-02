// SPDX-License-Identifier: Apache-2.0
#include "Core/Domain/Game.hpp"

#include "Core/Domain/Identifier.hpp"

namespace protonbsd::core {

Status validateGame(const Game& game) {
    if (!isValidIdentifier(game.id))
        return Error{ErrorCode::InvalidArgument,
                     "invalid game id '" + game.id +
                         "' (use 1 to 64 of a-z, 0-9, '.', '_', '-', starting with a letter or "
                         "digit)"};
    if (game.name.empty())
        return Error{ErrorCode::InvalidArgument, "the game name is empty"};
    if (!game.executable.is_absolute())
        return Error{ErrorCode::InvalidArgument,
                     "the executable must be an absolute path: '" + game.executable.string() + "'"};
    if (game.settings.backend && !isValidIdentifier(*game.settings.backend))
        return Error{ErrorCode::InvalidArgument,
                     "invalid backend id '" + *game.settings.backend + "'"};
    for (const auto& [name, value] : game.settings.environment)
        if (!isValidEnvironmentName(name))
            return Error{ErrorCode::InvalidArgument,
                         "invalid environment variable name '" + name + "'"};
    return success();
}

} // namespace protonbsd::core
