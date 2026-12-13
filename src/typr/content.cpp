#include <typr/content.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace typr {

namespace detail {
#ifdef TYPR_ENABLE_SQLITE
Result<std::shared_ptr<IContentProvider>> makeSqliteContentProviderImpl(
    std::string dbPath,
    ContentQuery query);
#endif
} // namespace detail

namespace {

[[nodiscard]] std::string toLowerAscii(std::string_view sv) {
    std::string out(sv);
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

class StringProvider final : public IContentProvider {
public:
    StringProvider(std::string text, std::optional<QuoteMeta> quote)
        : m_text(std::move(text)), m_quote(std::move(quote)) {}

    [[nodiscard]] Result<ContentChunk> nextChunk() override {
        if (m_exhausted) {
            return makeError(ErrorCode::EmptyContent, "StringProvider exhausted");
        }
        m_exhausted = true;
        return ContentChunk{m_text, m_quote};
    }

    void reset() override {
        m_exhausted = false;
    }

    [[nodiscard]] bool isExhausted() const noexcept override {
        return m_exhausted;
    }

    void setLogSink(LogSink sink) override {
        m_logSink = std::move(sink);
    }

private:
    std::string m_text;
    std::optional<QuoteMeta> m_quote;
    bool m_exhausted = false;
    LogSink m_logSink;
};

class FileProvider final : public IContentProvider {
public:
    FileProvider(std::string filepath, ContentQuery query)
        : m_filepath(std::move(filepath)), m_query(std::move(query)) {}

    [[nodiscard]] Result<ContentChunk> nextChunk() override {
        if (m_exhausted) {
            return makeError(ErrorCode::EmptyContent, "FileProvider exhausted");
        }

        if (m_query.mode == ContentMode::CommonWords) {
            return makeError(ErrorCode::Unsupported,
                             "CommonWords mode is only supported by database providers");
        }

        std::ifstream file(m_filepath);
        if (!file.is_open()) {
            emitLog(m_logSink, LogLevel::Error, "FileProvider: failed to open " + m_filepath);
            return makeError(ErrorCode::FileError, "Failed to open content file: " + m_filepath);
        }

        std::string result;
        if (m_query.mode == ContentMode::Sentences) {
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(file, line)) {
                while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
                    line.pop_back();
                }
                if (!line.empty()) {
                    lines.push_back(std::move(line));
                }
            }
            if (lines.empty()) {
                m_exhausted = true;
                return makeError(ErrorCode::EmptyContent, "Content file is empty: " + m_filepath);
            }
            const size_t take = m_query.limit > 0 ? std::min(lines.size(), m_query.limit) : lines.size();
            for (size_t i = 0; i < take; ++i) {
                if (i > 0) result.push_back(' ');
                result += lines[i];
            }
        } else {
            std::vector<std::string> words;
            std::string word;
            while (file >> word) {
                if (m_query.minWordLength > 0 && word.size() < m_query.minWordLength) continue;
                if (m_query.maxWordLength > 0 && word.size() > m_query.maxWordLength) continue;
                words.push_back(std::move(word));
            }
            if (words.empty()) {
                m_exhausted = true;
                return makeError(ErrorCode::EmptyContent, "No matching words in file: " + m_filepath);
            }
            std::random_device rd;
            std::mt19937 rng(rd());
            std::ranges::shuffle(words, rng);
            const size_t take = m_query.limit > 0 ? std::min(words.size(), m_query.limit) : words.size();
            for (size_t i = 0; i < take; ++i) {
                if (i > 0) result.push_back(' ');
                result += words[i];
            }
        }

        m_exhausted = true;
        return ContentChunk{std::move(result), std::nullopt};
    }

    void reset() override {
        m_exhausted = false;
    }

    [[nodiscard]] bool isExhausted() const noexcept override {
        return m_exhausted;
    }

    void setLogSink(LogSink sink) override {
        m_logSink = std::move(sink);
    }

private:
    std::string m_filepath;
    ContentQuery m_query;
    bool m_exhausted = false;
    LogSink m_logSink;
};

} // namespace

std::string_view toString(ContentMode mode) noexcept {
    switch (mode) {
        case ContentMode::Sentences:   return "sentences";
        case ContentMode::CommonWords: return "common_words";
        case ContentMode::RandomWords: return "random_words";
    }
    return "unknown";
}

Result<ContentMode> contentModeFromString(std::string_view text) {
    const std::string lower = toLowerAscii(text);
    if (lower == "sentences")    return ContentMode::Sentences;
    if (lower == "common_words") return ContentMode::CommonWords;
    if (lower == "random_words") return ContentMode::RandomWords;
    return makeError(ErrorCode::InvalidMode, "Unknown content mode: " + std::string(text));
}

Result<std::shared_ptr<IContentProvider>> makeStringProvider(
    std::string text,
    std::optional<QuoteMeta> quote) {
    if (text.empty()) {
        return makeError(ErrorCode::InvalidArgument, "StringProvider text must not be empty");
    }
    return std::make_shared<StringProvider>(std::move(text), std::move(quote));
}

Result<std::shared_ptr<IContentProvider>> makeFileProvider(
    std::string filepath,
    ContentQuery query) {
    if (filepath.empty()) {
        return makeError(ErrorCode::InvalidArgument, "FileProvider path must not be empty");
    }
    return std::make_shared<FileProvider>(std::move(filepath), std::move(query));
}

Result<std::shared_ptr<IContentProvider>> makeSqliteContentProvider(
    std::string dbPath,
    ContentQuery query) {
    if (dbPath.empty()) {
        return makeError(ErrorCode::InvalidArgument, "SQLite content DB path must not be empty");
    }
#ifdef TYPR_ENABLE_SQLITE
    return detail::makeSqliteContentProviderImpl(std::move(dbPath), std::move(query));
#else
    (void)query;
    return makeError(ErrorCode::Unsupported, "SQLite support was disabled at build time (TYPR_ENABLE_SQLITE=OFF)");
#endif
}

} // namespace typr
