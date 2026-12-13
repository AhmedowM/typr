/**
 * @file logger.hpp
 * @brief Thread-safe logging interface and built-in file/stdout sink.
 */
#pragma once

#include <typr/error.hpp>
#include <typr/export.h>

#include <memory>
#include <string_view>

namespace typr {

/**
 * @brief Severity levels for diagnostic log messages.
 */
enum class LogLevel {
    Debug = 0, ///< Detailed internal diagnostic trace.
    Info,      ///< Normal lifecycle and operational events.
    Warning,   ///< Recoverable anomalies or misconfigurations.
    Error,     ///< Critical failures affecting an operation.
    None       ///< Threshold sentinel: suppresses all log output.
};

/**
 * @brief Convert a @ref LogLevel to its lowercase name.
 * @param level Severity level.
 * @return One of "debug", "info", "warning", "error", or "none".
 */
[[nodiscard]] TYPR_API std::string_view toString(LogLevel level) noexcept;

/**
 * @brief Parse a case-insensitive string into a @ref LogLevel.
 * @param text Input string (e.g. "info", "WARNING").
 * @return Parsed @ref LogLevel, or @ref ErrorCode::InvalidArgument.
 */
[[nodiscard]] TYPR_API Result<LogLevel> logLevelFromString(std::string_view text);

/**
 * @brief Abstract logging port injected into @ref Engine and storage backends.
 *
 * Implementations must be thread-safe if shared across threads (e.g. between
 * @ref Engine and @ref IRepository).
 */
class TYPR_API ILogger {
public:
    virtual ~ILogger() = default;

    /**
     * @brief Record a message at the given severity.
     * @param level   Message severity.
     * @param message UTF-8 message text.
     */
    virtual void log(LogLevel level, std::string_view message) = 0;

    /** @brief Return the current minimum severity threshold. */
    [[nodiscard]] virtual LogLevel level() const noexcept = 0;

    /** @brief Update the minimum severity threshold. */
    virtual void setLevel(LogLevel level) noexcept = 0;
};

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Thread-safe logger supporting stdout and multiple append-mode files.
 *
 * Uses PIMPL to keep mutex and file handles private across DLL boundaries.
 */
class TYPR_API Logger final : public ILogger {
public:
    /**
     * @brief Create a new @ref Logger instance.
     * @param level        Minimum log severity threshold.
     * @param enableStdout Whether to mirror messages to @c stdout.
     * @return Shared pointer to the created logger.
     */
    [[nodiscard]] static std::shared_ptr<Logger> create(
        LogLevel level = LogLevel::Info,
        bool enableStdout = false);

    ~Logger() override;

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) noexcept;
    Logger& operator=(Logger&&) noexcept;

    void log(LogLevel level, std::string_view message) override;
    [[nodiscard]] LogLevel level() const noexcept override;
    void setLevel(LogLevel level) noexcept override;

    /**
     * @brief Open a log file in append mode and attach it as an output sink.
     * @param filepath Path to the log file.
     * @return Empty result on success, or @ref ErrorCode::FileError on failure.
     */
    [[nodiscard]] Result<void> addFile(std::string_view filepath);

    /**
     * @brief Enable or disable mirroring log messages to @c stdout.
     * @param enable @c true to enable stdout output.
     */
    void setStdoutEnabled(bool enable) noexcept;

private:
    struct Impl;
    explicit Logger(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> m_impl;
};

TYPR_MSVC_WARNING_POP

} // namespace typr
