/**
 * @file internal_helpers.hpp
 * @brief Private helper utilities for libtypr implementation files.
 */
#pragma once

#include <typr/error.hpp>
#include <typr/log.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace typr {

[[nodiscard]] inline std::unexpected<Error> makeError(ErrorCode code, std::string msg = {}) {
    if (msg.empty()) {
        return std::unexpected<Error>(Error{code});
    }
    return std::unexpected<Error>(Error{code, std::move(msg)});
}

inline void emitLog(const LogSink& sink, LogLevel level, std::string_view message) {
    if (sink) {
        sink(level, message);
    }
}

} // namespace typr
