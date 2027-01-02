// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/FileGameRepository.hpp"

#include "Core/Configuration/ConfigurationCodec.hpp"
#include "Platform/Filesystem/Files.hpp"

#include <algorithm>
#include <system_error>

namespace protonbsd::platform {
namespace fs = std::filesystem;
using core::Error;
using core::ErrorCode;

core::Result<core::IGameRepository::Listing> FileGameRepository::list() {
    Listing listing;
    std::error_code error;
    fs::directory_iterator entries(directory_, error);
    if (error == std::errc::no_such_file_or_directory)
        return listing; // no game was ever added
    for (; !error && entries != fs::directory_iterator(); entries.increment(error)) {
        const auto& path = entries->path();
        if (path.extension() != ".toml")
            continue;
        auto game = load(path.stem().string());
        if (game)
            listing.games.push_back(std::move(game).value());
        else
            listing.invalid.push_back(game.error());
    }
    if (error)
        return Error{ErrorCode::Io, directory_.string() + ": " + error.message()};
    std::sort(listing.games.begin(), listing.games.end(),
              [](const core::Game& a, const core::Game& b) { return a.id < b.id; });
    return listing;
}

core::Result<core::Game> FileGameRepository::load(const std::string& id) {
    const auto path = fileOf(id);
    const auto content = readFile(path);
    if (!content) {
        if (content.error().code == ErrorCode::NotFound)
            return Error{ErrorCode::NotFound, "unknown game '" + id + "'"};
        return content.error();
    }
    auto game = core::parseGame(content.value(), path.string());
    if (game && game.value().id != id)
        return Error{ErrorCode::InvalidData,
                     path.string() + ": the file name does not match id '" + game.value().id + "'"};
    return game;
}

core::Status FileGameRepository::save(const core::Game& game) {
    if (auto status = core::validateGame(game); !status)
        return status; // the id becomes a file name
    if (auto status = createPrivateDirectories(directory_); !status)
        return status;
    return writeFileAtomically(fileOf(game.id), core::serializeGame(game));
}

core::Status FileGameRepository::remove(const std::string& id) {
    std::error_code error;
    const bool removed = fs::remove(fileOf(id), error);
    if (error)
        return Error{ErrorCode::Io, fileOf(id).string() + ": " + error.message()};
    if (!removed)
        return Error{ErrorCode::NotFound, "unknown game '" + id + "'"};
    return core::success();
}

} // namespace protonbsd::platform
