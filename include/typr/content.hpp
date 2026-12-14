/**
 * @file content.hpp
 * @brief Content provider port (@ref IContentProvider) and built-in string, file, and JSON backends.
 */
#pragma once

#include <typr/error.hpp>
#include <typr/export.h>
#include <typr/log.hpp>
#include <typr/snapshot.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace typr {

/**
 * @brief Content selection strategy for file and database providers.
 */
enum class ContentMode {
    Sentences = 0, ///< Full sentences/quotes (DB: @c typing_sentences; File: lines).
    CommonWords,   ///< Words ordered by frequency (DB only).
    RandomWords    ///< Words in randomized order (DB or shuffled file words).
};

/**
 * @brief Convert a @ref ContentMode to its canonical lowercase string.
 * @param mode Content mode.
 * @return One of "sentences", "common_words", or "random_words".
 */
[[nodiscard]] TYPR_API std::string_view toString(ContentMode mode) noexcept;

/**
 * @brief Parse a case-insensitive string into a @ref ContentMode.
 * @param text Input string ("sentences", "common_words", "random_words").
 * @return Parsed @ref ContentMode, or @ref ErrorCode::InvalidMode.
 */
[[nodiscard]] TYPR_API Result<ContentMode> contentModeFromString(std::string_view text);

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Query and filtering parameters for content providers.
 */
struct TYPR_API ContentQuery {
    ContentMode mode = ContentMode::CommonWords; ///< Selection mode.
    size_t limit = 300;                          ///< Maximum rows/words per chunk.
    std::optional<std::string> difficulty;       ///< Sentence difficulty filter ("Easy", "Normal", "Hard", "Expert").
    size_t minWordLength = 0;                    ///< Inclusive minimum word length (0 = unbounded).
    size_t maxWordLength = 0;                    ///< Inclusive maximum word length (0 = unbounded).
};

/**
 * @brief A UTF-8 content chunk returned by an @ref IContentProvider, with optional quote metadata.
 */
struct TYPR_API ContentChunk {
    std::string text;               ///< Raw UTF-8 text (normalized by @ref Engine's text pipeline).
    std::optional<QuoteMeta> quote; ///< Optional quote source/author attribution.
};

TYPR_MSVC_WARNING_POP

/**
 * @brief Abstract content source port consumed by @ref Engine.
 *
 * Callers targeting WASM, embedded, or custom data sources can implement this
 * interface directly without depending on filesystem I/O.
 */
class TYPR_API IContentProvider {
public:
    virtual ~IContentProvider() = default;

    /**
     * @brief Fetch the next UTF-8 typing chunk.
     * @return Next non-empty @ref ContentChunk, or an error (@ref ErrorCode::EmptyContent
     *         when exhausted, @ref ErrorCode::ContentFailed / @ref ErrorCode::FileError on I/O failure).
     */
    [[nodiscard]] virtual Result<ContentChunk> nextChunk() = 0;

    /** @brief Reset the provider back to the beginning of its content stream. */
    virtual void reset() = 0;

    /** @brief Return @c true if no further chunks are available until @ref reset(). */
    [[nodiscard]] virtual bool isExhausted() const noexcept = 0;

    /** @brief Attach or replace an optional diagnostic log sink. */
    virtual void setLogSink(LogSink sink) { (void)sink; }
};

/**
 * @brief Create an in-memory string content provider.
 * @param text  UTF-8 source text.
 * @param quote Optional quote attribution metadata.
 * @return Shared pointer to the provider, or @ref ErrorCode::InvalidArgument if empty.
 */
[[nodiscard]] TYPR_API Result<std::shared_ptr<IContentProvider>> makeStringProvider(
    std::string text,
    std::optional<QuoteMeta> quote = std::nullopt);

/**
 * @brief Create a file-backed content provider.
 * @param filepath Path to a UTF-8 text file.
 * @param query    Optional mode/limit settings (supports Sentences and RandomWords).
 * @return Shared pointer to the provider, or @ref ErrorCode::InvalidArgument if @p filepath is empty.
 */
[[nodiscard]] TYPR_API Result<std::shared_ptr<IContentProvider>> makeFileProvider(
    std::string filepath,
    ContentQuery query = ContentQuery{ContentMode::Sentences, 300, std::nullopt, 0, 0});

/**
 * @brief Create a JSON file-backed content provider (supports words packs and quotes packs).
 * @param jsonPath Path to a UTF-8 JSON content file (e.g. @c words_en.json or @c quotes_en.json).
 * @param query    Query mode, limit, difficulty, and word-length filters.
 * @return Shared pointer to the provider, or @ref ErrorCode::InvalidArgument if @p jsonPath is empty.
 */
[[nodiscard]] TYPR_API Result<std::shared_ptr<IContentProvider>> makeJsonContentProvider(
    std::string jsonPath,
    ContentQuery query = {});

/**
 * @brief Create an in-memory JSON content provider from a UTF-8 JSON payload.
 * @param jsonText UTF-8 JSON content string (words pack or quotes pack).
 * @param query    Query mode, limit, difficulty, and word-length filters.
 * @return Shared pointer to the provider, or @ref ErrorCode::InvalidArgument / @ref ErrorCode::ContentFailed on parse failure.
 */
[[nodiscard]] TYPR_API Result<std::shared_ptr<IContentProvider>> makeJsonStringContentProvider(
    std::string jsonText,
    ContentQuery query = {});

/**
 * @brief Wrap a base @ref IContentProvider to prioritize words containing target weak codepoints.
 * @param base       Underlying word provider (must be non-null).
 * @param targetKeys Codepoints to prioritize (e.g. lowest-accuracy keys from @ref IRepository::getKeyStats()).
 * @return Shared pointer to the weak-key drill provider, or @ref ErrorCode::InvalidArgument if @p base is null.
 */
[[nodiscard]] TYPR_API Result<std::shared_ptr<IContentProvider>> makeWeakKeyProvider(
    std::shared_ptr<IContentProvider> base,
    std::vector<char32_t> targetKeys);

} // namespace typr
