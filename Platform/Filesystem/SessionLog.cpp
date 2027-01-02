// SPDX-License-Identifier: Apache-2.0
#include "Platform/Filesystem/SessionLog.hpp"

#include "Platform/Filesystem/Files.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <system_error>

#include <unistd.h>

namespace protonbsd::platform {
namespace fs = std::filesystem;
using core::Error;
using core::ErrorCode;

namespace {

/// Current UTC time; `format` is a strftime format, followed by milliseconds.
std::string utcNow(const char* format) {
    const auto now = std::chrono::system_clock::now();
    const auto seconds = std::chrono::system_clock::to_time_t(now);
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() %
        1000;
    std::tm utc{};
    ::gmtime_r(&seconds, &utc);
    std::array<char, 64> date{};
    std::strftime(date.data(), date.size(), format, &utc);
    std::array<char, 80> result{};
    std::snprintf(result.data(), result.size(), "%s.%03dZ", date.data(),
                  static_cast<int>(milliseconds));
    return result.data();
}

} // namespace

SessionLog::SessionLog(fs::path path, std::ofstream output)
    : path_(std::move(path)), output_(std::move(output)) {}

core::Result<std::unique_ptr<SessionLog>>
SessionLog::open(const fs::path& root, const std::string& gameId, core::EventBus& events) {
    const auto directory = root / gameId;
    if (const auto status = createPrivateDirectories(directory); !status)
        return status.error();
    const auto path =
        directory / (utcNow("%Y%m%dT%H%M%S") + "-" + std::to_string(::getpid()) + ".jsonl");
    // Created empty first, to get private permissions.
    if (const auto status = writeFileAtomically(path, ""); !status)
        return status.error();
    std::ofstream output(path, std::ios::app);
    if (!output)
        return Error{ErrorCode::Io, path.string() + ": cannot be opened"};

    std::unique_ptr<SessionLog> log(new SessionLog(path, std::move(output)));
    log->subscription_ =
        events.subscribe([raw = log.get()](const core::Event& event) { raw->write(event); });
    return log;
}

void SessionLog::write(const core::Event& event) {
    const nlohmann::ordered_json line{{"time", utcNow("%Y-%m-%dT%H:%M:%S")},
                                      {"level", core::toString(event.level)},
                                      {"type", event.type},
                                      {"fields", event.fields}};
    // `replace`: text coming from a game is not always valid UTF-8.
    output_ << line.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << std::endl;
}

core::Result<fs::path> latestLog(const fs::path& root, const std::string& gameId) {
    fs::path latest;
    std::error_code error;
    fs::directory_iterator entries(root / gameId, error);
    for (; !error && entries != fs::directory_iterator(); entries.increment(error))
        if (entries->path().extension() == ".jsonl" &&
            entries->path().filename() > latest.filename())
            latest = entries->path();
    if (error && error != std::errc::no_such_file_or_directory)
        return Error{ErrorCode::Io, (root / gameId).string() + ": " + error.message()};
    if (latest.empty())
        return Error{ErrorCode::NotFound, "no log for game '" + gameId + "'"};
    return latest;
}

} // namespace protonbsd::platform
