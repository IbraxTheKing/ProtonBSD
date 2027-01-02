// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Contracts/IGameRepository.hpp"

#include <filesystem>

namespace protonbsd::platform {

/// One TOML file per game: <directory>/<id>.toml
class FileGameRepository final : public core::IGameRepository {
public:
    explicit FileGameRepository(std::filesystem::path directory)
        : directory_(std::move(directory)) {}

    core::Result<Listing> list() override;
    core::Result<core::Game> load(const std::string& id) override;
    core::Status save(const core::Game& game) override;
    core::Status remove(const std::string& id) override;

private:
    [[nodiscard]] std::filesystem::path fileOf(const std::string& id) const {
        return directory_ / (id + ".toml");
    }

    std::filesystem::path directory_;
};

} // namespace protonbsd::platform
