/**
 * @file log.hpp
 * @brief Lightweight logging callback types (@ref LogLevel and @ref LogSink).
 *
 * @c libtypr intentionally avoids filesystem or console logging dependencies
 * so it builds cleanly for desktop, WASM, and embedded targets. Host
 * applications can attach any sink (e.g., @c spdlog, @c stderr, or a file).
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
 * @param level Log severity level.
 * @return One of "DEBUG", "INFO", "WARN", or "ERROR".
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

/**
 * @brief Helper to emit a log message if @p sink is non-empty.
 * @param sink    Optional callback sink.
 * @param level   Severity level.
 * @param message Diagnostic message.
 */
inline void emitLog(const LogSink& sink, LogLevel level, std::string_view message) {
    if (sink) {
        sink(level, message);
    }
}

} // namespace typr
