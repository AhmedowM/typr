#include "internal_helpers.hpp"

#include <typr/repository.hpp>

#include <sqlite3.h>

#include <array>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace typr::detail {

namespace {

constexpr const char* kSchemaSql = R"sql(
CREATE TABLE IF NOT EXISTS sessions (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    timestamp TEXT NOT NULL,
    mode TEXT NOT NULL,
    total_chars INTEGER NOT NULL,
    correct_chars INTEGER NOT NULL,
    incorrect_chars INTEGER NOT NULL DEFAULT 0,
    extra_chars INTEGER NOT NULL DEFAULT 0,
    missed_chars INTEGER NOT NULL DEFAULT 0,
    duration_ms INTEGER NOT NULL,
    wpm REAL NOT NULL,
    wpm_raw REAL NOT NULL,
    accuracy REAL NOT NULL,
    consistency REAL NOT NULL DEFAULT 100.0
);
CREATE INDEX IF NOT EXISTS idx_sessions_mode ON sessions(mode);
CREATE INDEX IF NOT EXISTS idx_sessions_timestamp ON sessions(timestamp);
CREATE TABLE IF NOT EXISTS key_stats (
    codepoint INTEGER PRIMARY KEY,
    hits INTEGER NOT NULL DEFAULT 0,
    misses INTEGER NOT NULL DEFAULT 0,
    total_latency_ms REAL NOT NULL DEFAULT 0.0
);
)sql";

constexpr std::array<const char*, 4> kMigrations = {
    "ALTER TABLE sessions ADD COLUMN incorrect_chars INTEGER NOT NULL DEFAULT 0;",
    "ALTER TABLE sessions ADD COLUMN extra_chars INTEGER NOT NULL DEFAULT 0;",
    "ALTER TABLE sessions ADD COLUMN missed_chars INTEGER NOT NULL DEFAULT 0;",
    "ALTER TABLE sessions ADD COLUMN consistency REAL NOT NULL DEFAULT 100.0;",
};

constexpr const char* kSelectCols =
    "id, timestamp, mode, correct_chars, incorrect_chars, extra_chars, missed_chars, "
    "duration_ms, wpm, wpm_raw, accuracy, consistency";

struct SqliteDbDeleter {
    void operator()(sqlite3* db) const noexcept {
        if (db) {
            sqlite3_close(db);
        }
    }
};

struct SqliteStmtDeleter {
    void operator()(sqlite3_stmt* stmt) const noexcept {
        if (stmt) {
            sqlite3_finalize(stmt);
        }
    }
};

using SqliteDb = std::unique_ptr<sqlite3, SqliteDbDeleter>;
using SqliteStmt = std::unique_ptr<sqlite3_stmt, SqliteStmtDeleter>;

[[nodiscard]] SessionData rowToSessionData(sqlite3_stmt* stmt) {
    SessionData data{};
    data.id = sqlite3_column_int64(stmt, 0);
    if (const auto* ts = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1))) {
        data.timestamp = ts;
    }
    if (const auto* mode = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2))) {
        data.mode = mode;
    }
    data.correctChars = sqlite3_column_int64(stmt, 3);
    data.incorrectChars = sqlite3_column_int64(stmt, 4);
    data.extraChars = sqlite3_column_int64(stmt, 5);
    data.missedChars = sqlite3_column_int64(stmt, 6);
    data.durationMs = sqlite3_column_int64(stmt, 7);
    data.wpm = sqlite3_column_double(stmt, 8);
    data.wpmRaw = sqlite3_column_double(stmt, 9);
    data.accuracy = sqlite3_column_double(stmt, 10);
    data.consistency = sqlite3_column_double(stmt, 11);
    return data;
}

class SqliteRepository final : public IRepository {
public:
    explicit SqliteRepository(SqliteDb db) noexcept
        : m_db(std::move(db)) {}

    void setLogSink(LogSink sink) override {
        std::lock_guard lock(m_mutex);
        m_logSink = std::move(sink);
    }

    [[nodiscard]] Result<int64_t> saveSession(const SessionData& data) override {
        std::lock_guard lock(m_mutex);
        constexpr const char* sql =
            "INSERT INTO sessions (timestamp, mode, total_chars, correct_chars, "
            "incorrect_chars, extra_chars, missed_chars, duration_ms, wpm, wpm_raw, "
            "accuracy, consistency) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";

        auto stmtRes = prepare(sql);
        if (!stmtRes) return std::unexpected(stmtRes.error());
        auto& stmt = *stmtRes;

        sqlite3_bind_text(stmt.get(), 1, data.timestamp.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 2, data.mode.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt.get(), 3, data.totalChars());
        sqlite3_bind_int64(stmt.get(), 4, data.correctChars);
        sqlite3_bind_int64(stmt.get(), 5, data.incorrectChars);
        sqlite3_bind_int64(stmt.get(), 6, data.extraChars);
        sqlite3_bind_int64(stmt.get(), 7, data.missedChars);
        sqlite3_bind_int64(stmt.get(), 8, data.durationMs);
        sqlite3_bind_double(stmt.get(), 9, data.wpm);
        sqlite3_bind_double(stmt.get(), 10, data.wpmRaw);
        sqlite3_bind_double(stmt.get(), 11, data.accuracy);
        sqlite3_bind_double(stmt.get(), 12, data.consistency);

        if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
            return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
        }
        return static_cast<int64_t>(sqlite3_last_insert_rowid(m_db.get()));
    }

    [[nodiscard]] Result<std::optional<SessionData>> getSession(int64_t id) const override {
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols + " FROM sessions WHERE id = ?";

        auto stmtRes = prepare(sql.c_str());
        if (!stmtRes) return std::unexpected(stmtRes.error());
        auto& stmt = *stmtRes;

        sqlite3_bind_int64(stmt.get(), 1, id);
        const int rc = sqlite3_step(stmt.get());
        if (rc == SQLITE_ROW) {
            return std::optional<SessionData>{rowToSessionData(stmt.get())};
        }
        if (rc == SQLITE_DONE) {
            return std::optional<SessionData>{std::nullopt};
        }
        return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
    }

    [[nodiscard]] Result<std::vector<SessionData>> getAll() const override {
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols + " FROM sessions ORDER BY id DESC";
        return queryList(sql.c_str());
    }

    [[nodiscard]] Result<std::vector<SessionData>> getRecent(int64_t limit) const override {
        if (limit <= 0) {
            return std::vector<SessionData>{};
        }
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols + " FROM sessions ORDER BY id DESC LIMIT ?";

        auto stmtRes = prepare(sql.c_str());
        if (!stmtRes) return std::unexpected(stmtRes.error());
        auto& stmt = *stmtRes;
        sqlite3_bind_int64(stmt.get(), 1, limit);
        return collectRows(stmt.get());
    }

    [[nodiscard]] Result<int64_t> getCount() const override {
        std::lock_guard lock(m_mutex);
        auto stmtRes = prepare("SELECT COUNT(*) FROM sessions");
        if (!stmtRes) return std::unexpected(stmtRes.error());
        const int rc = sqlite3_step(stmtRes->get());
        if (rc == SQLITE_ROW) {
            return static_cast<int64_t>(sqlite3_column_int64(stmtRes->get(), 0));
        }
        return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
    }

    [[nodiscard]] Result<bool> deleteSession(int64_t id) override {
        std::lock_guard lock(m_mutex);
        auto stmtRes = prepare("DELETE FROM sessions WHERE id = ?");
        if (!stmtRes) return std::unexpected(stmtRes.error());
        sqlite3_bind_int64(stmtRes->get(), 1, id);
        if (sqlite3_step(stmtRes->get()) != SQLITE_DONE) {
            return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
        }
        return sqlite3_changes(m_db.get()) > 0;
    }

    [[nodiscard]] Result<void> clearAll() override {
        std::lock_guard lock(m_mutex);
        char* errMsg = nullptr;
        if (sqlite3_exec(m_db.get(), "DELETE FROM sessions", nullptr, nullptr, &errMsg) != SQLITE_OK) {
            const std::string msg = errMsg ? errMsg : sqlite3_errmsg(m_db.get());
            if (errMsg) sqlite3_free(errMsg);
            return makeError(ErrorCode::StorageFailed, msg);
        }
        return {};
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestWpm() const override {
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols + " FROM sessions ORDER BY wpm DESC LIMIT 1";
        return querySingle(sql.c_str());
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestRawWpm() const override {
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols + " FROM sessions ORDER BY wpm_raw DESC LIMIT 1";
        return querySingle(sql.c_str());
    }

    [[nodiscard]] Result<double> getAverageWpm() const override {
        std::lock_guard lock(m_mutex);
        auto stmtRes = prepare("SELECT COALESCE(AVG(wpm), 0.0) FROM sessions");
        if (!stmtRes) return std::unexpected(stmtRes.error());
        if (sqlite3_step(stmtRes->get()) == SQLITE_ROW) {
            return sqlite3_column_double(stmtRes->get(), 0);
        }
        return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
    }

    [[nodiscard]] Result<std::vector<SessionData>> getSessionsByMode(std::string_view mode) const override {
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols + " FROM sessions WHERE mode = ? ORDER BY id DESC";

        auto stmtRes = prepare(sql.c_str());
        if (!stmtRes) return std::unexpected(stmtRes.error());
        auto& stmt = *stmtRes;
        sqlite3_bind_text(stmt.get(), 1, mode.data(), static_cast<int>(mode.size()), SQLITE_TRANSIENT);
        return collectRows(stmt.get());
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestWpmByMode(std::string_view mode) const override {
        std::lock_guard lock(m_mutex);
        const std::string sql = std::string("SELECT ") + kSelectCols +
            " FROM sessions WHERE mode = ? ORDER BY wpm DESC LIMIT 1";

        auto stmtRes = prepare(sql.c_str());
        if (!stmtRes) return std::unexpected(stmtRes.error());
        auto& stmt = *stmtRes;
        sqlite3_bind_text(stmt.get(), 1, mode.data(), static_cast<int>(mode.size()), SQLITE_TRANSIENT);
        const int rc = sqlite3_step(stmt.get());
        if (rc == SQLITE_ROW) {
            return std::optional<SessionData>{rowToSessionData(stmt.get())};
        }
        if (rc == SQLITE_DONE) {
            return std::optional<SessionData>{std::nullopt};
        }
        return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
    }

    [[nodiscard]] Result<void> recordKeyStats(std::span<const KeyStat> stats) override {
        if (stats.empty()) return {};
        std::lock_guard lock(m_mutex);

        constexpr const char* sql =
            "INSERT INTO key_stats (codepoint, hits, misses, total_latency_ms) VALUES (?, ?, ?, ?) "
            "ON CONFLICT(codepoint) DO UPDATE SET "
            "hits = hits + excluded.hits, "
            "misses = misses + excluded.misses, "
            "total_latency_ms = total_latency_ms + excluded.total_latency_ms";

        sqlite3_exec(m_db.get(), "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr);
        auto stmtRes = prepare(sql);
        if (!stmtRes) {
            sqlite3_exec(m_db.get(), "ROLLBACK;", nullptr, nullptr, nullptr);
            return std::unexpected(stmtRes.error());
        }
        auto& stmt = *stmtRes;

        for (const auto& ks : stats) {
            sqlite3_reset(stmt.get());
            sqlite3_clear_bindings(stmt.get());
            sqlite3_bind_int64(stmt.get(), 1, static_cast<sqlite3_int64>(ks.codepoint));
            sqlite3_bind_int64(stmt.get(), 2, static_cast<sqlite3_int64>(ks.hits));
            sqlite3_bind_int64(stmt.get(), 3, static_cast<sqlite3_int64>(ks.misses));
            sqlite3_bind_double(stmt.get(), 4, ks.totalLatencyMs);
            if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
                const std::string err = sqlite3_errmsg(m_db.get());
                sqlite3_exec(m_db.get(), "ROLLBACK;", nullptr, nullptr, nullptr);
                return makeError(ErrorCode::StorageFailed, err);
            }
        }

        sqlite3_exec(m_db.get(), "COMMIT;", nullptr, nullptr, nullptr);
        return {};
    }

    [[nodiscard]] Result<std::vector<KeyStat>> getKeyStats() const override {
        std::lock_guard lock(m_mutex);
        auto stmtRes = prepare("SELECT codepoint, hits, misses, total_latency_ms FROM key_stats ORDER BY codepoint ASC");
        if (!stmtRes) return std::unexpected(stmtRes.error());

        std::vector<KeyStat> out;
        int rc = SQLITE_OK;
        while ((rc = sqlite3_step(stmtRes->get())) == SQLITE_ROW) {
            KeyStat ks{};
            ks.codepoint = static_cast<char32_t>(sqlite3_column_int64(stmtRes->get(), 0));
            ks.hits = static_cast<uint32_t>(sqlite3_column_int64(stmtRes->get(), 1));
            ks.misses = static_cast<uint32_t>(sqlite3_column_int64(stmtRes->get(), 2));
            ks.totalLatencyMs = sqlite3_column_double(stmtRes->get(), 3);
            out.push_back(ks);
        }
        if (rc != SQLITE_DONE) {
            return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
        }
        return out;
    }

    [[nodiscard]] Result<void> clearKeyStats() override {
        std::lock_guard lock(m_mutex);
        char* errMsg = nullptr;
        if (sqlite3_exec(m_db.get(), "DELETE FROM key_stats", nullptr, nullptr, &errMsg) != SQLITE_OK) {
            const std::string msg = errMsg ? errMsg : sqlite3_errmsg(m_db.get());
            if (errMsg) sqlite3_free(errMsg);
            return makeError(ErrorCode::StorageFailed, msg);
        }
        return {};
    }

private:
    [[nodiscard]] Result<SqliteStmt> prepare(const char* sql) const {
        sqlite3_stmt* raw = nullptr;
        if (sqlite3_prepare_v2(m_db.get(), sql, -1, &raw, nullptr) != SQLITE_OK) {
            return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
        }
        return SqliteStmt(raw);
    }

    [[nodiscard]] Result<std::vector<SessionData>> collectRows(sqlite3_stmt* stmt) const {
        std::vector<SessionData> out;
        int rc = SQLITE_OK;
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            out.push_back(rowToSessionData(stmt));
        }
        if (rc != SQLITE_DONE) {
            return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
        }
        return out;
    }

    [[nodiscard]] Result<std::vector<SessionData>> queryList(const char* sql) const {
        auto stmtRes = prepare(sql);
        if (!stmtRes) return std::unexpected(stmtRes.error());
        return collectRows(stmtRes->get());
    }

    [[nodiscard]] Result<std::optional<SessionData>> querySingle(const char* sql) const {
        auto stmtRes = prepare(sql);
        if (!stmtRes) return std::unexpected(stmtRes.error());
        const int rc = sqlite3_step(stmtRes->get());
        if (rc == SQLITE_ROW) {
            return std::optional<SessionData>{rowToSessionData(stmtRes->get())};
        }
        if (rc == SQLITE_DONE) {
            return std::optional<SessionData>{std::nullopt};
        }
        return makeError(ErrorCode::StorageFailed, sqlite3_errmsg(m_db.get()));
    }

    mutable std::mutex m_mutex;
    SqliteDb m_db;
    LogSink m_logSink;
};

} // namespace

Result<std::shared_ptr<IRepository>> openSqliteRepositoryImpl(std::string dbPath) {
    if (dbPath != ":memory:") {
        std::error_code ec;
        const auto parent = std::filesystem::path(dbPath).parent_path();
        if (!parent.empty()) {
            std::filesystem::create_directories(parent, ec);
        }
    }

    sqlite3* rawDb = nullptr;
    if (sqlite3_open(dbPath.c_str(), &rawDb) != SQLITE_OK) {
        const std::string msg = rawDb ? sqlite3_errmsg(rawDb) : "out of memory";
        SqliteDb guard(rawDb);
        return makeError(ErrorCode::StorageFailed, "Failed to open SQLite DB '" + dbPath + "': " + msg);
    }
    SqliteDb db(rawDb);

    sqlite3_exec(db.get(), "PRAGMA journal_mode=WAL; PRAGMA busy_timeout=3000;", nullptr, nullptr, nullptr);

    char* errMsg = nullptr;
    if (sqlite3_exec(db.get(), kSchemaSql, nullptr, nullptr, &errMsg) != SQLITE_OK) {
        const std::string msg = errMsg ? errMsg : sqlite3_errmsg(db.get());
        if (errMsg) sqlite3_free(errMsg);
        return makeError(ErrorCode::StorageFailed, "Failed to initialize sessions schema: " + msg);
    }

    // Apply idempotent migrations for pre-existing databases.
    for (const char* migration : kMigrations) {
        sqlite3_exec(db.get(), migration, nullptr, nullptr, nullptr);
    }

    return std::make_shared<SqliteRepository>(std::move(db));
}

} // namespace typr::detail
