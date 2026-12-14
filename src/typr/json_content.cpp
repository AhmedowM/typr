#include "internal_helpers.hpp"

#include <glaze/glaze.hpp>
#include <typr/content.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <mutex>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace typr {

namespace detail {

struct QuoteEntry {
    std::string text;
    std::string source;
    std::string author;
    std::string difficulty{"Normal"};
};

struct ContentPack {
    std::string language;
    std::vector<std::string> words;
    std::vector<QuoteEntry> quotes;
};

} // namespace detail

namespace {

using detail::ContentPack;
using detail::QuoteEntry;

[[nodiscard]] std::string toLowerAscii(std::string_view sv) {
    std::string out(sv);
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

[[nodiscard]] Result<std::string> readWholeFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return makeError(ErrorCode::FileError, "Failed to open JSON content file: " + path);
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

class JsonContentProvider final : public IContentProvider {
public:
    JsonContentProvider(std::string source, bool isFilePath, ContentQuery query)
        : m_source(std::move(source)),
          m_isFilePath(isFilePath),
          m_query(std::move(query)),
          m_rng(std::random_device{}()) {}

    [[nodiscard]] Result<ContentChunk> nextChunk() override {
        std::lock_guard lock(m_mutex);
        if (!m_loaded) {
            if (auto loadRes = loadLocked(); !loadRes) {
                return std::unexpected(loadRes.error());
            }
        }

        const size_t limit = m_query.limit > 0 ? m_query.limit : 300;
        std::string result;
        std::optional<QuoteMeta> quoteMeta;
        size_t rowCount = 0;

        if (m_query.mode == ContentMode::Sentences) {
            std::vector<size_t> indices;
            indices.reserve(m_pack.quotes.size());
            const std::string wantedDiff =
                (m_query.difficulty && !m_query.difficulty->empty())
                    ? toLowerAscii(*m_query.difficulty)
                    : std::string{};

            for (size_t i = 0; i < m_pack.quotes.size(); ++i) {
                if (m_pack.quotes[i].text.empty()) {
                    continue;
                }
                if (!wantedDiff.empty() && toLowerAscii(m_pack.quotes[i].difficulty) != wantedDiff) {
                    continue;
                }
                indices.push_back(i);
            }

            if (indices.empty()) {
                return makeError(ErrorCode::EmptyContent, "JSON content pack has no matching quotes");
            }

            std::ranges::shuffle(indices, m_rng);
            const size_t take = std::min(limit, indices.size());
            for (size_t k = 0; k < take; ++k) {
                const auto& q = m_pack.quotes[indices[k]];
                if (!result.empty()) {
                    result.push_back(' ');
                }
                result += q.text;
                ++rowCount;
                if (rowCount == 1 && (!q.source.empty() || !q.author.empty())) {
                    quoteMeta = QuoteMeta{q.source, q.author};
                }
            }
            if (rowCount > 1) {
                quoteMeta.reset();
            }
        } else {
            std::vector<size_t> indices;
            indices.reserve(m_pack.words.size());
            for (size_t i = 0; i < m_pack.words.size(); ++i) {
                const auto& w = m_pack.words[i];
                if (w.empty()) {
                    continue;
                }
                if (m_query.minWordLength > 0 && w.size() < m_query.minWordLength) {
                    continue;
                }
                if (m_query.maxWordLength > 0 && w.size() > m_query.maxWordLength) {
                    continue;
                }
                indices.push_back(i);
            }

            if (indices.empty()) {
                return makeError(ErrorCode::EmptyContent, "JSON content pack has no matching words");
            }

            if (m_query.mode == ContentMode::RandomWords) {
                std::ranges::shuffle(indices, m_rng);
            }

            const size_t take = std::min(limit, indices.size());
            for (size_t k = 0; k < take; ++k) {
                if (!result.empty()) {
                    result.push_back(' ');
                }
                result += m_pack.words[indices[k]];
            }
        }

        if (result.empty()) {
            return makeError(ErrorCode::EmptyContent, "JSON content pack returned empty chunk");
        }
        return ContentChunk{std::move(result), std::move(quoteMeta)};
    }

    void reset() override {}

    [[nodiscard]] bool isExhausted() const noexcept override {
        return false;
    }

    void setLogSink(LogSink sink) override {
        std::lock_guard lock(m_mutex);
        m_logSink = std::move(sink);
    }

private:
    [[nodiscard]] Result<void> loadLocked() {
        std::string payload;
        if (m_isFilePath) {
            auto fileRes = readWholeFile(m_source);
            if (!fileRes) {
                emitLog(m_logSink, LogLevel::Error, fileRes.error().message);
                return std::unexpected(fileRes.error());
            }
            payload = std::move(*fileRes);
        } else {
            payload = m_source;
        }

        ContentPack parsed;
        constexpr glz::opts kOpts{.error_on_unknown_keys = false};
        if (auto ec = glz::read<kOpts>(parsed, payload); ec) {
            std::string msg = "Failed to parse JSON content: " + glz::format_error(ec, payload);
            emitLog(m_logSink, LogLevel::Error, msg);
            return makeError(ErrorCode::ContentFailed, std::move(msg));
        }

        m_pack = std::move(parsed);
        m_loaded = true;
        return {};
    }

    std::string m_source;
    bool m_isFilePath = true;
    ContentQuery m_query;
    mutable std::mutex m_mutex;
    bool m_loaded = false;
    ContentPack m_pack;
    std::mt19937 m_rng;
    LogSink m_logSink;
};

} // namespace

namespace detail {

Result<std::shared_ptr<IContentProvider>> makeJsonContentProviderImpl(
    std::string jsonPath,
    ContentQuery query) {
    return std::make_shared<JsonContentProvider>(std::move(jsonPath), true, std::move(query));
}

Result<std::shared_ptr<IContentProvider>> makeJsonStringContentProviderImpl(
    std::string jsonText,
    ContentQuery query) {
    return std::make_shared<JsonContentProvider>(std::move(jsonText), false, std::move(query));
}

} // namespace detail

} // namespace typr
