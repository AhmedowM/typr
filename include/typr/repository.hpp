/**
 * @file repository.hpp
 * @brief Session persistence port (@ref IRepository) with in-memory and JSONL/JSON backends.
 */
#pragma once

#include <typr/error.hpp>
#include <typr/export.h>
#include <typr/log.hpp>
#include <typr/stats.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace typr {

/**
 * @brief Abstract session persistence port.
 *
 * Implementations must be thread-safe for concurrent reads and writes.
 * Callers on WASM or embedded targets can provide their own implementation
 * (e.g. IndexedDB or flash storage) or use @ref makeMemoryRepository().
 */
class TYPR_API IRepository {
public:
    virtual ~IRepository() = default;

    /** @brief Attach or replace an optional diagnostic log sink. */
    virtual void setLogSink(LogSink sink) = 0;

    /**
     * @brief Persist a session record.
     * @param data Session record to store (its @c id field is ignored).
     * @return Newly assigned positive record ID, or an error.
     */
    [[nodiscard]] virtual Result<int64_t> saveSession(const SessionData& data) = 0;

    /**
     * @brief Retrieve a single session by ID.
     * @param id Session ID.
     * @return Matching @ref SessionData, @c std::nullopt if not found, or an error.
     */
    [[nodiscard]] virtual Result<std::optional<SessionData>> getSession(int64_t id) const = 0;

    /**
     * @brief Retrieve all stored sessions, most recent first.
     * @return Vector of sessions, or an error.
     */
    [[nodiscard]] virtual Result<std::vector<SessionData>> getAll() const = 0;

    /**
     * @brief Retrieve up to @p limit most recent sessions.
     * @param limit Maximum number of rows (<= 0 returns empty vector).
     * @return Vector of recent sessions, or an error.
     */
    [[nodiscard]] virtual Result<std::vector<SessionData>> getRecent(int64_t limit) const = 0;

    /**
     * @brief Return the total number of persisted sessions.
     */
    [[nodiscard]] virtual Result<int64_t> getCount() const = 0;

    /**
     * @brief Delete a session by ID.
     * @param id Session ID.
     * @return @c true if a row was deleted, @c false if no such ID existed, or an error.
     */
    [[nodiscard]] virtual Result<bool> deleteSession(int64_t id) = 0;

    /**
     * @brief Remove all stored sessions.
     */
    [[nodiscard]] virtual Result<void> clearAll() = 0;

    /**
     * @brief Return the session with the highest net WPM.
     */
    [[nodiscard]] virtual Result<std::optional<SessionData>> getBestWpm() const = 0;

    /**
     * @brief Return the session with the highest raw WPM.
     */
    [[nodiscard]] virtual Result<std::optional<SessionData>> getBestRawWpm() const = 0;

    /**
     * @brief Compute the arithmetic mean WPM across all stored sessions (0.0 if empty).
     */
    [[nodiscard]] virtual Result<double> getAverageWpm() const = 0;

    /**
     * @brief Retrieve all sessions matching @p mode (e.g. "time:30", "words:25", "quote", "zen"), most recent first.
     */
    [[nodiscard]] virtual Result<std::vector<SessionData>> getSessionsByMode(std::string_view mode) const = 0;

    /**
     * @brief Return the session with the highest net WPM for a specific @p mode label.
     */
    [[nodiscard]] virtual Result<std::optional<SessionData>> getBestWpmByMode(std::string_view mode) const = 0;

    /**
     * @brief Accumulate per-codepoint hit/miss/latency stats into lifetime key analytics.
     */
    [[nodiscard]] virtual Result<void> recordKeyStats(std::span<const KeyStat> stats) = 0;

    /**
     * @brief Retrieve all persisted lifetime per-codepoint analytics, sorted by codepoint.
     */
    [[nodiscard]] virtual Result<std::vector<KeyStat>> getKeyStats() const = 0;

    /**
     * @brief Clear all persisted lifetime key analytics.
     */
    [[nodiscard]] virtual Result<void> clearKeyStats() = 0;
};

/**
 * @brief Create a thread-safe in-memory @ref IRepository (useful for tests, WASM, and ephemeral runs).
 * @return Shared pointer to a new in-memory repository.
 */
[[nodiscard]] TYPR_API std::shared_ptr<IRepository> makeMemoryRepository();

/**
 * @brief Open or create a JSONL/JSON-backed @ref IRepository in @p dirPath.
 *
 * Persists session records in @c sessions.jsonl (append-only JSON Lines) and
 * lifetime per-key analytics in @c stats.json inside @p dirPath.
 *
 * @param dirPath Directory path where @c sessions.jsonl and @c stats.json are stored.
 * @return Shared pointer to the opened repository, or @ref ErrorCode::StorageFailed / @ref ErrorCode::InvalidArgument.
 */
[[nodiscard]] TYPR_API Result<std::shared_ptr<IRepository>> openJsonRepository(std::string dirPath);

} // namespace typr
