#include <typr/logger.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

namespace typr {

namespace {

[[nodiscard]] std::string formatUtcTimestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm tmInfo{};
#if defined(_WIN32)
    gmtime_s(&tmInfo, &now);
#else
    gmtime_r(&now, &tmInfo);
#endif
    std::array<char, 24> buf{};
    const size_t n = std::strftime(buf.data(), buf.size(), "%Y-%m-%d %H:%M:%S", &tmInfo);
    return std::string(buf.data(), n);
}

[[nodiscard]] std::string_view levelTag(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug:   return "DEBUG";
        case LogLevel::Info:    return "INFO";
        case LogLevel::Warning: return "WARNING";
        case LogLevel::Error:   return "ERROR";
        case LogLevel::None:    return "NONE";
    }
    return "UNKNOWN";
}

[[nodiscard]] std::string toLowerAscii(std::string_view sv) {
    std::string out(sv);
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

} // namespace

std::string_view toString(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug:   return "debug";
        case LogLevel::Info:    return "info";
        case LogLevel::Warning: return "warning";
        case LogLevel::Error:   return "error";
        case LogLevel::None:    return "none";
    }
    return "none";
}

Result<LogLevel> logLevelFromString(std::string_view text) {
    const std::string lower = toLowerAscii(text);
    if (lower == "debug")   return LogLevel::Debug;
    if (lower == "info")    return LogLevel::Info;
    if (lower == "warning") return LogLevel::Warning;
    if (lower == "error")   return LogLevel::Error;
    if (lower == "none")    return LogLevel::None;
    return makeError(ErrorCode::InvalidArgument, "Unknown log level: " + std::string(text));
}

struct Logger::Impl {
    mutable std::mutex mutex;
    LogLevel minLevel = LogLevel::Info;
    bool stdoutEnabled = false;
    std::vector<std::ofstream> files;
};

Logger::Logger(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl)) {}

Logger::~Logger() = default;
Logger::Logger(Logger&&) noexcept = default;
Logger& Logger::operator=(Logger&&) noexcept = default;

std::shared_ptr<Logger> Logger::create(LogLevel level, bool enableStdout) {
    auto impl = std::make_unique<Impl>();
    impl->minLevel = level;
    impl->stdoutEnabled = enableStdout;
    return std::shared_ptr<Logger>(new Logger(std::move(impl)));
}

void Logger::log(LogLevel level, std::string_view message) {
    if (!m_impl || level == LogLevel::None) {
        return;
    }

    std::lock_guard lock(m_impl->mutex);
    if (m_impl->minLevel == LogLevel::None ||
        static_cast<int>(level) < static_cast<int>(m_impl->minLevel)) {
        return;
    }

    const std::string line = "[" + formatUtcTimestamp() + "] [" +
                             std::string(levelTag(level)) + "] " +
                             std::string(message) + "\n";

    if (m_impl->stdoutEnabled) {
        std::cout << line << std::flush;
    }
    for (auto& file : m_impl->files) {
        if (file.is_open()) {
            file << line << std::flush;
        }
    }
}

LogLevel Logger::level() const noexcept {
    if (!m_impl) {
        return LogLevel::None;
    }
    std::lock_guard lock(m_impl->mutex);
    return m_impl->minLevel;
}

void Logger::setLevel(LogLevel level) noexcept {
    if (!m_impl) {
        return;
    }
    std::lock_guard lock(m_impl->mutex);
    m_impl->minLevel = level;
}

Result<void> Logger::addFile(std::string_view filepath) {
    if (!m_impl) {
        return makeError(ErrorCode::InvalidState, "Logger is moved-from");
    }
    if (filepath.empty()) {
        return makeError(ErrorCode::InvalidArgument, "Log file path is empty");
    }

    std::ofstream stream{std::string(filepath), std::ios::out | std::ios::app};
    if (!stream.is_open()) {
        return makeError(ErrorCode::FileError, "Failed to open log file: " + std::string(filepath));
    }

    std::lock_guard lock(m_impl->mutex);
    m_impl->files.push_back(std::move(stream));
    return {};
}

void Logger::setStdoutEnabled(bool enable) noexcept {
    if (!m_impl) {
        return;
    }
    std::lock_guard lock(m_impl->mutex);
    m_impl->stdoutEnabled = enable;
}

} // namespace typr
