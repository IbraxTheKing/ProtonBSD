// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Result.hpp"
#include "Core/Events/EventBus.hpp"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

namespace protonbsd::platform {

/// Structured log of one launch: one JSON object per line, in
/// <root>/<game id>/<UTC time>-<pid>.jsonl
class SessionLog {
public:
    [[nodiscard]] static core::Result<std::unique_ptr<SessionLog>>
    open(const std::filesystem::path& root, const std::string& gameId, core::EventBus& events);

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }
    /// Where the output of the program of this session belongs.
    [[nodiscard]] std::filesystem::path outputPath() const { return outputOf(path_); }
    [[nodiscard]] static std::filesystem::path outputOf(std::filesystem::path log) {
        return log.replace_extension(".output.txt");
    }

private:
    SessionLog(std::filesystem::path path, std::ofstream output);
    void write(const core::Event& event);

    std::filesystem::path path_;
    std::ofstream output_;
    core::EventBus::Subscription subscription_;
};

/// The most recent log of a game.
[[nodiscard]] core::Result<std::filesystem::path> latestLog(const std::filesystem::path& root,
                                                            const std::string& gameId);

} // namespace protonbsd::platform
