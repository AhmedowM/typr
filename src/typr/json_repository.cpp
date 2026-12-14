#include "internal_helpers.hpp"

#include <glaze/glaze.hpp>
#include <typr/repository.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace typr {

namespace detail {

struct KeyStatDto {
    uint32_t codepoint = 0;
    uint32_t hits = 0;
    uint32_t misses = 0;
    double totalLatencyMs = 0.0;
};

} // namespace detail

namespace {

using detail::KeyStatDto;

[[nodiscard]] Result<void> writeAtomicFile(const std::filesystem::path& target, const std::string& content) {
    std::error_code ec;
    const auto parent = target.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            return makeError(ErrorCode::StorageFailed, "Failed to create directory: " + ec.message());
        }
    }

    const auto tmpPath = std::filesystem::path(target.string() + ".tmp");
    {
        std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            return makeError(ErrorCode::StorageFailed, "Failed to open temp file for write: " + tmpPath.string());
        }
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out.good()) {
            return makeError(ErrorCode::StorageFailed, "Failed while writing file: " + tmpPath.string());
        }
    }

    std::filesystem::rename(tmpPath, target, ec);
    if (ec) {
        std::filesystem::remove(target, ec);
        ec.clear();
        std::filesystem::rename(tmpPath, target, ec);
        if (ec) {
            std::filesystem::remove(tmpPath, ec);
            return makeError(ErrorCode::StorageFailed, "Failed to finalize atomic write: " + ec.message());
        }
    }
    return {};
}

class JsonRepository final : public IRepository {
public:
    explicit JsonRepository(std::filesystem::path dirPath)
        : m_dirPath(std::move(dirPath)),
          m_sessionsPath(m_dirPath / "sessions.jsonl"),
          m_statsPath(m_dirPath / "stats.json") {}

    [[nodiscard]] Result<void> init() {
        std::lock_guard lock(m_mutex);
        std::error_code ec;
        std::filesystem::create_directories(m_dirPath, ec);
        if (ec) {
            return makeError(ErrorCode::StorageFailed, "Failed to create repository directory: " + ec.message());
        }

        if (std::filesystem::exists(m_sessionsPath, ec)) {
            std::ifstream in(m_sessionsPath, std::ios::binary);
            if (!in.is_open()) {
                return makeError(ErrorCode::StorageFailed, "Failed to open sessions.jsonl: " + m_sessionsPath.string());
            }
            std::string line;
            constexpr glz::opts kOpts{.error_on_unknown_keys = false};
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.empty()) {
                    continue;
                }
                SessionData row;
                if (auto err = glz::read<kOpts>(row, line); err) {
                    emitLog(m_logSink, LogLevel::Warn,
                            "Skipping malformed JSONL line in sessions.jsonl: " + glz::format_error(err, line));
                    continue;
                }
                if (row.id >= m_nextId) {
                    m_nextId = row.id + 1;
                }
                m_sessions.push_back(std::move(row));
            }
        }

        if (std::filesystem::exists(m_statsPath, ec)) {
            std::ifstream in(m_statsPath, std::ios::binary);
            if (!in.is_open()) {
                return makeError(ErrorCode::StorageFailed, "Failed to open stats.json: " + m_statsPath.string());
            }
            std::ostringstream ss;
            ss << in.rdbuf();
            const std::string payload = ss.str();
            if (!payload.empty()) {
                std::vector<KeyStatDto> dtos;
                constexpr glz::opts kOpts{.error_on_unknown_keys = false};
                if (auto err = glz::read<kOpts>(dtos, payload); err) {
                    return makeError(ErrorCode::StorageFailed,
                                     "Failed to parse stats.json: " + glz::format_error(err, payload));
                }
                std::vector<KeyStat> stats;
                stats.reserve(dtos.size());
                for (const auto& dto : dtos) {
                    stats.push_back(KeyStat{
                        static_cast<char32_t>(dto.codepoint),
                        dto.hits,
                        dto.misses,
                        dto.totalLatencyMs});
                }
                std::ranges::sort(stats, {}, &KeyStat::codepoint);
                m_keyStats = std::move(stats);
            }
        }

        return {};
    }

    void setLogSink(LogSink sink) override {
        std::lock_guard lock(m_mutex);
        m_logSink = std::move(sink);
    }

    [[nodiscard]] Result<int64_t> saveSession(const SessionData& data) override {
        std::lock_guard lock(m_mutex);
        SessionData copy = data;
        copy.id = m_nextId++;

        std::string line;
        if (auto ec = glz::write_json(copy, line); ec) {
            return makeError(ErrorCode::StorageFailed, "Failed to serialize session record");
        }
        line.push_back('\n');

        std::ofstream out(m_sessionsPath, std::ios::binary | std::ios::app);
        if (!out.is_open()) {
            return makeError(ErrorCode::StorageFailed, "Failed to open sessions.jsonl for append");
        }
        out.write(line.data(), static_cast<std::streamsize>(line.size()));
        out.flush();
        if (!out.good()) {
            return makeError(ErrorCode::StorageFailed, "Failed to append to sessions.jsonl");
        }

        m_sessions.push_back(std::move(copy));
        return m_sessions.back().id;
    }

    [[nodiscard]] Result<std::optional<SessionData>> getSession(int64_t id) const override {
        std::lock_guard lock(m_mutex);
        for (const auto& s : m_sessions) {
            if (s.id == id) {
                return s;
            }
        }
        return std::optional<SessionData>{std::nullopt};
    }

    [[nodiscard]] Result<std::vector<SessionData>> getAll() const override {
        std::lock_guard lock(m_mutex);
        std::vector<SessionData> out = m_sessions;
        std::ranges::reverse(out);
        return out;
    }

    [[nodiscard]] Result<std::vector<SessionData>> getRecent(int64_t limit) const override {
        std::lock_guard lock(m_mutex);
        std::vector<SessionData> out;
        if (limit <= 0) {
            return out;
        }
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
        auto it = std::ranges::find_if(m_sessions, [id](const SessionData& s) {
            return s.id == id;
        });
        if (it == m_sessions.end()) {
            return false;
        }
        m_sessions.erase(it);
        if (auto res = rewriteSessionsLocked(); !res) {
            return std::unexpected(res.error());
        }
        return true;
    }

    [[nodiscard]] Result<void> clearAll() override {
        std::lock_guard lock(m_mutex);
        m_sessions.clear();
        return rewriteSessionsLocked();
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestWpm() const override {
        std::lock_guard lock(m_mutex);
        if (m_sessions.empty()) {
            return std::optional<SessionData>{std::nullopt};
        }
        auto it = std::ranges::max_element(m_sessions, {}, &SessionData::wpm);
        return *it;
    }

    [[nodiscard]] Result<std::optional<SessionData>> getBestRawWpm() const override {
        std::lock_guard lock(m_mutex);
        if (m_sessions.empty()) {
            return std::optional<SessionData>{std::nullopt};
        }
        auto it = std::ranges::max_element(m_sessions, {}, &SessionData::wpmRaw);
        return *it;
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
            if (s.mode == mode && (!best || s.wpm > best->wpm)) {
                best = s;
            }
        }
        return best;
    }

    [[nodiscard]] Result<void> recordKeyStats(std::span<const KeyStat> stats) override {
        std::lock_guard lock(m_mutex);
        for (const auto& ks : stats) {
            auto it = std::ranges::lower_bound(m_keyStats, ks.codepoint, {}, &KeyStat::codepoint);
            if (it != m_keyStats.end() && it->codepoint == ks.codepoint) {
                it->hits += ks.hits;
                it->misses += ks.misses;
                it->totalLatencyMs += ks.totalLatencyMs;
            } else {
                m_keyStats.insert(it, ks);
            }
        }
        return writeStatsLocked();
    }

    [[nodiscard]] Result<std::vector<KeyStat>> getKeyStats() const override {
        std::lock_guard lock(m_mutex);
        return m_keyStats;
    }

    [[nodiscard]] Result<void> clearKeyStats() override {
        std::lock_guard lock(m_mutex);
        m_keyStats.clear();
        return writeStatsLocked();
    }

private:
    [[nodiscard]] Result<void> rewriteSessionsLocked() const {
        std::string payload;
        for (const auto& s : m_sessions) {
            std::string line;
            if (auto ec = glz::write_json(s, line); ec) {
                return makeError(ErrorCode::StorageFailed, "Failed to serialize session record");
            }
            payload += line;
            payload.push_back('\n');
        }
        return writeAtomicFile(m_sessionsPath, payload);
    }

    [[nodiscard]] Result<void> writeStatsLocked() const {
        std::vector<KeyStatDto> dtos;
        dtos.reserve(m_keyStats.size());
        for (const auto& ks : m_keyStats) {
            dtos.push_back(KeyStatDto{
                static_cast<uint32_t>(ks.codepoint),
                ks.hits,
                ks.misses,
                ks.totalLatencyMs});
        }
        std::string payload;
        if (auto ec = glz::write_json(dtos, payload); ec) {
            return makeError(ErrorCode::StorageFailed, "Failed to serialize key stats");
        }
        return writeAtomicFile(m_statsPath, payload);
    }

    std::filesystem::path m_dirPath;
    std::filesystem::path m_sessionsPath;
    std::filesystem::path m_statsPath;
    mutable std::mutex m_mutex;
    int64_t m_nextId = 1;
    std::vector<SessionData> m_sessions;
    std::vector<KeyStat> m_keyStats;
    LogSink m_logSink;
};

} // namespace

namespace detail {

Result<std::shared_ptr<IRepository>> openJsonRepositoryImpl(std::string dirPath) {
    auto repo = std::make_shared<JsonRepository>(std::filesystem::path(std::move(dirPath)));
    if (auto res = repo->init(); !res) {
        return std::unexpected(res.error());
    }
    return repo;
}

} // namespace detail

} // namespace typr
