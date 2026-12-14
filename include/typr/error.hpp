/**
 * @file error.hpp
 * @brief Error codes, structured error values, and @c std::expected result alias.
 */
#pragma once

#include <typr/export.h>

#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace typr {

/**
 * @brief Machine-readable error categories returned by typr operations.
 */
enum class ErrorCode {
    None = 0,        ///< No error (sentinel value).
    InvalidArgument, ///< Caller passed an invalid argument or configuration.
    InvalidMode,     ///< Unrecognized typing or content mode.
    AlreadyRunning,  ///< Operation rejected because the engine is already active.
    NotRunning,      ///< Operation requires an active (or paused) session.
    InvalidState,    ///< Illegal state transition.
    EmptyContent,    ///< Content provider returned no text.
    ContentFailed,   ///< Content provider encountered an I/O or query failure.
    StorageFailed,   ///< Repository persistence or query failure.
    FileError,       ///< Filesystem open/read/write failure.
    NotFound,        ///< Requested entity (e.g. session ID) does not exist.
    Unsupported,     ///< Feature unsupported on the current target or configuration.
    Unknown          ///< Unclassified error.
};

/**
 * @brief Convert an @ref ErrorCode to a stable human-readable label.
 * @param code Error code to describe.
 * @return Non-owning string view of the error label.
 */
[[nodiscard]] TYPR_API std::string_view toString(ErrorCode code) noexcept;

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Rich error payload carried by @ref Result.
 */
struct TYPR_API Error {
    ErrorCode code = ErrorCode::Unknown; ///< Machine-readable error category.
    std::string message;                 ///< Human-readable diagnostic message.

    Error() = default;

    explicit Error(ErrorCode c)
        : code(c), message(toString(c)) {}

    Error(ErrorCode c, std::string msg)
        : code(c), message(std::move(msg)) {}

    [[nodiscard]] bool operator==(const Error&) const = default;
};

TYPR_MSVC_WARNING_POP

/**
 * @brief Standard result type for all fallible typr operations.
 * @tparam T Value type on success (may be @c void).
 */
template <typename T>
using Result = std::expected<T, Error>;

} // namespace typr
