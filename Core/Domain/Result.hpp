// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <string>
#include <utility>
#include <variant>

namespace protonbsd::core {

enum class ErrorCode {
    InvalidArgument, // the caller supplied something malformed
    InvalidData,     // a file on disk is malformed
    NotFound,
    AlreadyExists,
    Unavailable, // supported in principle, but not on this system right now
    PermissionDenied,
    Io,
    Cancelled, // stopped on request
    Internal,
};

struct Error {
    ErrorCode code{ErrorCode::Internal};
    std::string message;
};

/// Either a value or an Error. Expected failures travel through Result;
/// exceptions are reserved for programming errors and exhausted resources.
template <typename T>
class [[nodiscard]] Result {
public:
    Result(T value) : state_(std::in_place_index<0>, std::move(value)) {}
    Result(Error error) : state_(std::in_place_index<1>, std::move(error)) {}

    [[nodiscard]] bool ok() const noexcept { return state_.index() == 0; }
    explicit operator bool() const noexcept { return ok(); }

    [[nodiscard]] T& value() & { return std::get<0>(state_); }
    [[nodiscard]] const T& value() const& { return std::get<0>(state_); }
    [[nodiscard]] T&& value() && { return std::get<0>(std::move(state_)); }
    [[nodiscard]] const Error& error() const { return std::get<1>(state_); }

private:
    std::variant<T, Error> state_;
};

struct Unit {};
using Status = Result<Unit>;

inline Status success() { return Unit{}; }

} // namespace protonbsd::core
