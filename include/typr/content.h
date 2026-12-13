#ifndef CONTENT_H
#define CONTENT_H

#include "export.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ContentProvider ContentProvider;
typedef struct Logger Logger;

/// @brief A chunk of text content returned by a ContentProvider.
typedef struct ContentChunk {
    char text[4096]; ///< Chunk text content.
    size_t length;   ///< Text length in bytes (excluding null terminator).
} ContentChunk;

/// @brief Content selection mode for providers.
typedef enum ContentMode {
    CONTENT_MODE_SENTENCES,    ///< Full sentences (DB: typing_sentences; File: lines)
    CONTENT_MODE_COMMON_WORDS, ///< Words by frequency (DB only; File: unsupported)
    CONTENT_MODE_RANDOM_WORDS  ///< Words in random order (DB: ORDER BY RANDOM; File: shuffle)
} ContentMode;

/// @brief Thread safety: ContentProvider is NOT thread-safe. Callers must provide
///        external synchronization when using the same instance from multiple threads.

// ── Factory Functions ────────────────────────────────────────────────────────

/// @brief Create a ContentProvider from a string.
/// @param text Source text (copied internally).
/// @return New ContentProvider, or NULL on allocation failure.
TYPR_API ContentProvider* contentProviderFromString(const char* text);

/// @brief Create a ContentProvider reading from a file.
/// @param filepath Path to text file (copied internally).
/// @return New ContentProvider, or NULL on allocation failure.
TYPR_API ContentProvider* contentProviderFromFile(const char* filepath);

/// @brief Create a ContentProvider backed by a SQLite database.
///        Default mode: CONTENT_MODE_COMMON_WORDS, limit 300.
/// @param filepath Path to SQLite content database (copied internally).
/// @return New ContentProvider, or NULL on allocation failure.
TYPR_API ContentProvider* contentProviderFromDatabase(const char* filepath);

/// @brief Create a ContentProvider fetching from a URL.
/// @param url URL to fetch from (copied internally).
/// @return New ContentProvider, or NULL on allocation failure.
/// @note Currently falls back to default string; web provider not implemented.
TYPR_API ContentProvider* contentProviderFromWeb(const char* url);

/// @brief Destroy a ContentProvider and free resources.
/// @param provider ContentProvider to destroy (NULL is safe).
TYPR_API void contentProviderDestroy(ContentProvider* provider);

// ── Logger ───────────────────────────────────────────────────────────────────

/// @brief Attach a Logger for diagnostic output.
/// @param self   ContentProvider instance.
/// @param logger Logger to attach (NULL to detach).
TYPR_API void contentProviderSetLogger(ContentProvider* self, Logger* logger);

// ── Database Provider Configuration ──────────────────────────────────────────

/// @brief Set content selection mode.
/// @param self ContentProvider instance.
/// @param mode ContentMode to use.
TYPR_API void contentProviderSetMode(ContentProvider* self, ContentMode mode);

/// @brief Set maximum rows to fetch from database.
/// @param self  ContentProvider instance.
/// @param limit Maximum rows per query (default 300).
TYPR_API void contentProviderSetContentLimit(ContentProvider* self, size_t limit);

/// @brief Set difficulty filter for sentence queries (CONTENT_MODE_SENTENCES only).
///        Pass NULL to clear the filter.
/// @param self       ContentProvider instance.
/// @param difficulty Difficulty category ("Easy", "Normal", "Hard", "Expert") or NULL.
TYPR_API void contentProviderSetDifficultyFilter(ContentProvider* self, const char* difficulty);

/// @brief Set word length range filter for word queries (COMMON_WORDS / RANDOM_WORDS).
///        Pass both as 0 to clear the filter.
/// @param self    ContentProvider instance.
/// @param min_len Minimum word length (inclusive). 0 = no minimum.
/// @param max_len Maximum word length (inclusive). 0 = no maximum.
TYPR_API void contentProviderSetWordLengthRange(ContentProvider* self, size_t min_len, size_t max_len);

// ── Content Access ───────────────────────────────────────────────────────────

/// @brief Get the next content chunk.
/// @param provider ContentProvider instance.
/// @return ContentChunk with next content, or empty chunk if NULL/exhausted.
TYPR_API ContentChunk contentProviderGetNext(ContentProvider* provider);

/// @brief Reset provider to beginning of content.
/// @param provider ContentProvider instance (NULL is safe).
TYPR_API void contentProviderReset(ContentProvider* provider);

/// @brief Check if provider has exhausted its content.
/// @param provider ContentProvider instance.
/// @return true if all content consumed or provider is NULL.
TYPR_API bool contentProviderIsExhausted(ContentProvider* provider);

#ifdef __cplusplus
}
#endif

#endif // CONTENT_H