#include "internal_helpers.hpp"

#include <typr/content.hpp>

#include <sqlite3.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace typr::detail {

namespace {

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

[[nodiscard]] std::string columnString(sqlite3_stmt* stmt, int col) {
    const auto* raw = reinterpret_cast<const char*>(sqlite3_column_text(stmt, col));
    return raw ? std::string(raw) : std::string{};
}

class SqliteContentProvider final : public IContentProvider {
public:
    SqliteContentProvider(std::string dbPath, ContentQuery query)
        : m_dbPath(std::move(dbPath)), m_query(std::move(query)) {}

    [[nodiscard]] Result<ContentChunk> nextChunk() override {
        sqlite3* rawDb = nullptr;
        if (sqlite3_open_v2(m_dbPath.c_str(), &rawDb, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
            const std::string errMsg = rawDb ? sqlite3_errmsg(rawDb) : "out of memory";
            SqliteDb guard(rawDb);
            emitLog(m_logSink, LogLevel::Error, "SqliteContentProvider: open failed: " + errMsg);
            return makeError(ErrorCode::ContentFailed, "Failed to open content DB '" + m_dbPath + "': " + errMsg);
        }
        SqliteDb db(rawDb);

        std::string sql;
        const size_t limit = m_query.limit > 0 ? m_query.limit : 300;

        if (m_query.mode == ContentMode::Sentences) {
            if (m_query.difficulty && !m_query.difficulty->empty()) {
                sql = "SELECT text_content, source_title, source_author FROM typing_sentences "
                      "WHERE difficulty_category = ? ORDER BY RANDOM() LIMIT ?";
            } else {
                sql = "SELECT text_content, source_title, source_author FROM typing_sentences "
                      "ORDER BY RANDOM() LIMIT ?";
            }
        } else {
            sql = "SELECT word FROM words WHERE 1=1";
            if (m_query.minWordLength > 0) {
                sql += " AND word_length >= ?";
            }
            if (m_query.maxWordLength > 0) {
                sql += " AND word_length <= ?";
            }
            if (m_query.mode == ContentMode::CommonWords) {
                sql += " ORDER BY frequency_rank ASC LIMIT ?";
            } else {
                sql += " ORDER BY RANDOM() LIMIT ?";
            }
        }

        sqlite3_stmt* rawStmt = nullptr;
        if (sqlite3_prepare_v2(db.get(), sql.c_str(), -1, &rawStmt, nullptr) != SQLITE_OK) {
            const std::string errMsg = sqlite3_errmsg(db.get());
            emitLog(m_logSink, LogLevel::Error, "SqliteContentProvider: prepare failed: " + errMsg);
            return makeError(ErrorCode::ContentFailed, "Content query prepare failed: " + errMsg);
        }
        SqliteStmt stmt(rawStmt);

        int bindIdx = 1;
        if (m_query.mode == ContentMode::Sentences) {
            if (m_query.difficulty && !m_query.difficulty->empty()) {
                sqlite3_bind_text(stmt.get(), bindIdx++, m_query.difficulty->c_str(), -1, SQLITE_TRANSIENT);
            }
            sqlite3_bind_int64(stmt.get(), bindIdx++, static_cast<sqlite3_int64>(limit));
        } else {
            if (m_query.minWordLength > 0) {
                sqlite3_bind_int64(stmt.get(), bindIdx++, static_cast<sqlite3_int64>(m_query.minWordLength));
            }
            if (m_query.maxWordLength > 0) {
                sqlite3_bind_int64(stmt.get(), bindIdx++, static_cast<sqlite3_int64>(m_query.maxWordLength));
            }
            sqlite3_bind_int64(stmt.get(), bindIdx++, static_cast<sqlite3_int64>(limit));
        }

        std::string result;
        std::optional<QuoteMeta> quoteMeta;
        size_t rowCount = 0;
        int rc = SQLITE_OK;
        while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
            const std::string text = columnString(stmt.get(), 0);
            if (!text.empty()) {
                if (!result.empty()) {
                    result.push_back(' ');
                }
                result += text;
                ++rowCount;

                if (m_query.mode == ContentMode::Sentences && rowCount == 1) {
                    std::string src = columnString(stmt.get(), 1);
                    std::string author = columnString(stmt.get(), 2);
                    if (!src.empty() || !author.empty()) {
                        quoteMeta = QuoteMeta{std::move(src), std::move(author)};
                    }
                }
            }
        }

        if (rc != SQLITE_DONE) {
            const std::string errMsg = sqlite3_errmsg(db.get());
            return makeError(ErrorCode::ContentFailed, "Content query step failed: " + errMsg);
        }

        if (result.empty()) {
            return makeError(ErrorCode::EmptyContent, "Content query returned no rows");
        }

        // Only attach quote attribution when a single quote was fetched.
        if (rowCount > 1) {
            quoteMeta.reset();
        }

        return ContentChunk{std::move(result), std::move(quoteMeta)};
    }

    void reset() override {}

    [[nodiscard]] bool isExhausted() const noexcept override {
        return false;
    }

    void setLogSink(LogSink sink) override {
        m_logSink = std::move(sink);
    }

private:
    std::string m_dbPath;
    ContentQuery m_query;
    LogSink m_logSink;
};

} // namespace

Result<std::shared_ptr<IContentProvider>> makeSqliteContentProviderImpl(
    std::string dbPath,
    ContentQuery query) {
    return std::make_shared<SqliteContentProvider>(std::move(dbPath), std::move(query));
}

} // namespace typr::detail
