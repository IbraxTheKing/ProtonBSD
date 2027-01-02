// SPDX-License-Identifier: Apache-2.0
#include "Backends/WineBSD/WinePrefix.hpp"

#include "Platform/Filesystem/FileLock.hpp"
#include "Platform/Filesystem/Files.hpp"

#include <system_error>
#include <vector>

namespace protonbsd::winebsd {
namespace fs = std::filesystem;
using core::Error;
using core::ErrorCode;

core::Status WinePrefix::prepare(const std::string& wineVersion,
                                 const std::function<core::Status(Action)>& boot,
                                 const std::function<bool()>& cancelled) const {
    if (auto status = platform::createPrivateDirectories(directory_); !status)
        return status;
    const auto lock = platform::FileLock::acquire(directory_ / "lock", cancelled);
    if (!lock)
        return lock.error();

    const auto marker = directory_ / "wine-version";
    const auto prepared = platform::readFile(marker);
    if (prepared && prepared.value() == wineVersion)
        return core::success();
    if (!prepared && prepared.error().code != ErrorCode::NotFound)
        return prepared.error();

    if (auto status = boot(prepared ? Action::Update : Action::Create); !status)
        return status;
    // wineboot can report success after failing, so look at the result.
    std::error_code error;
    if (!fs::exists(winePath() / "system.reg", error))
        return Error{ErrorCode::Io, "Wine did not create the prefix " + winePath().string()};
    if (auto status = detachUserFolders(winePath()); !status)
        return status;
    return platform::writeFileAtomically(marker, wineVersion);
}

core::Status detachUserFolders(const fs::path& winePath) {
    std::error_code error;
    std::vector<fs::path> links;
    const auto users = winePath / "drive_c" / "users";
    // Does not follow the links it meets.
    fs::recursive_directory_iterator entries(users, error);
    for (; !error && entries != fs::recursive_directory_iterator(); entries.increment(error))
        if (entries->is_symlink(error) && !error) {
            const auto target = entries->path().parent_path() / fs::read_symlink(*entries, error);
            const auto inside = target.lexically_normal().lexically_relative(winePath);
            if (inside.empty() || *inside.begin() == "..")
                links.push_back(entries->path());
        }
    for (const auto& link : links) {
        if (!error)
            fs::remove(link, error);
        if (!error)
            fs::create_directory(link, error);
    }
    if (error)
        return Error{ErrorCode::Io, users.string() + ": " + error.message()};
    return core::success();
}

} // namespace protonbsd::winebsd
