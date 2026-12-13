/**
 * @file log.hpp
 * @brief Lightweight logging callback types (@ref LogLevel and @ref LogSink).
 */
#pragma once

#include <functional>
#include <string_view>

namespace typr {

/**
 * @brief Diagnostic severity levels emitted by @c libtypr.
 */
enum class LogLevel {
    Debug = 0, ///< Verbose diagnostic trace.
    Info,      ///< General lifecycle milestones.
    Warn,      ///< Recoverable anomalies (e.g. fallback or empty refill).
    Error      ///< Failures that abort an operation.
};

/**
 * @brief Convert a @ref LogLevel to its uppercase label.
 */
[[nodiscard]] constexpr std::string_view toString(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "UNKNOWN";
}

/**
 * @brief Non-owning diagnostic sink callback provided by the host application.
 */
using LogSink = std::function<void(LogLevel, std::string_view)>;

} // namespace typr
