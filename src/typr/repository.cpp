#include "internal_helpers.hpp"

#include <typr/repository.hpp>

#include <algorithm>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

namespace typr {

namespace detail {
#ifdef TYPR_ENABLE_SQLITE
Result<std::shared_ptr<IRepository>> openSqliteRepositoryImpl(std::string dbPath);
#endif
} // namespace detail

namespace {

class MemoryRepository final : public IRepository {
public:
    void setLogSink(LogSink sink) override {
        std::lock_guard lock(m_mutex);
        m_logSink = std::move(sink);
    }

    [[nodiscard]] Result<int64_t> saveSession(const SessionData& data) override {
        std::lock_guard lock(m_mutex);
        SessionData copy = data;
        copy.id = m_nextId++;
        m_sessions.push_back(std::move(copy));
        return m_sessions.back().id;
    }

    [[nodiscard]] Result<std::optional<SessionData>> getSession(int64_t id) const override {
        std::lock_guard lock(m_mutex);
        const auto it = std::ranges::find_if(m_sessions, [id](const SessionData& s) {
            return s.id == id;
        });
        if (it == m_sessions.end()) {
            return std::optional<SessionData>{std::nullopt};
        }
        return std::optional<SessionData>{*it};
    }

    [[nodiscard]] Result<std::vector<SessionData>> getAll() const override {
        std::lock_guard lock(m_mutex);
        std::vector<SessionData> out(m_sessions.rbegin(), m_sessions.rend());
        return out;
    }

    [[nodiscard]] Result<std::vector<SessionData>> getRecent(int64_t limit) const override {
        if (limit <= 0) {
            return std::vector<SessionData>{};
        }
        std::lock_guard lock(m_mutex);
        std::vector<SessionData> out;
        const auto count = static_cast<size_t>(std::min<int64_t>(limit, static_cast<int64_t>(m_sessions.size())));
        out.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            out.push_back(m_sessions[m_sessions.size() - 1 - i]);
        }
        return out;
    }

    [[nodiscard]] Result<int64_t> getCount() const override {
        std::lock_guard lock(m_mutex);
        return static_cast<int64_t>(m_sessions.size());
    }

    [[nodiscard]] Result<bool> deleteSession(int64_t id) override {
        std::lock_guard lock(m_mutex);
        const auto erased = std::erase_if(m_sessions, [id](const SessionData& s) {
            return s.id == id;
        });
        return erased > 0;
    }

    [[nodiscard]] Result<void> clearAll() override {
        std::lock_guard lock(m_mutex);
        m_sessions.clear();
        return {};
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestWpm() const override {
        std::lock_guard lock(m_mutex);
        if (m_sessions.empty()) {
            return std::optional<SessionData>{std::nullopt};
        }
        const auto it = std::ranges::max_element(m_sessions, {}, &SessionData::wpm);
        return std::optional<SessionData>{*it};
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestRawWpm() const override {
        std::lock_guard lock(m_mutex);
        if (m_sessions.empty()) {
            return std::optional<SessionData>{std::nullopt};
        }
        const auto it = std::ranges::max_element(m_sessions, {}, &SessionData::wpmRaw);
        return std::optional<SessionData>{*it};
    }

    [[nodiscard]] Result<double> getAverageWpm() const override {
        std::lock_guard lock(m_mutex);
        if (m_sessions.empty()) {
            return 0.0;
        }
        double sum = 0.0;
        for (const auto& s : m_sessions) {
            sum += s.wpm;
        }
        return sum / static_cast<double>(m_sessions.size());
    }

    [[nodiscard]] Result<std::vector<SessionData>> getSessionsByMode(std::string_view mode) const override {
        std::lock_guard lock(m_mutex);
        std::vector<SessionData> out;
        for (auto it = m_sessions.rbegin(); it != m_sessions.rend(); ++it) {
            if (it->mode == mode) {
                out.push_back(*it);
            }
        }
        return out;
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestWpmByMode(std::string_view mode) const override {
        std::lock_guard lock(m_mutex);
        std::optional<SessionData> best;
        for (const auto& s : m_sessions) {
            if (s.mode == mode && (!best.has_value() || s.wpm > best->wpm)) {
                best = s;
            }
        }
        return best;
    }

    [[nodiscard]] Result<void> recordKeyStats(std::span<const KeyStat> stats) override {
        std::lock_guard lock(m_mutex);
        for (const auto& ks : stats) {
            auto& entry = m_keyStats[ks.codepoint];
            entry.codepoint = ks.codepoint;
            entry.hits += ks.hits;
            entry.misses += ks.misses;
            entry.totalLatencyMs += ks.totalLatencyMs;
        }
        return {};
    }

    [[nodiscard]] Result<std::vector<KeyStat>> getKeyStats() const override {
        std::lock_guard lock(m_mutex);
        std::vector<KeyStat> out;
        out.reserve(m_keyStats.size());
        for (const auto& [cp, stat] : m_keyStats) {
            out.push_back(stat);
        }
        return out;
    }

    [[nodiscard]] Result<void> clearKeyStats() override {
        std::lock_guard lock(m_mutex);
        m_keyStats.clear();
        return {};
    }

private:
    mutable std::mutex m_mutex;
    int64_t m_nextId = 1;
    std::vector<SessionData> m_sessions;
    std::map<char32_t, KeyStat> m_keyStats;
    LogSink m_logSink;
};

} // namespace

std::shared_ptr<IRepository> makeMemoryRepository() {
    return std::make_shared<MemoryRepository>();
}

Result<std::shared_ptr<IRepository>> openSqliteRepository(std::string dbPath) {
    if (dbPath.empty()) {
        return makeError(ErrorCode::InvalidArgument, "SQLite repository path must not be empty");
    }
#ifdef TYPR_ENABLE_SQLITE
    return detail::openSqliteRepositoryImpl(std::move(dbPath));
#else
    return makeError(ErrorCode::Unsupported, "SQLite support was disabled at build time (TYPR_ENABLE_SQLITE=OFF)");
#endif
}

} // namespace typr
