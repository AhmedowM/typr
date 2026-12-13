/**
 * @file typr.h
 * @brief Stable C11/C17 ABI for the typr typing engine library (libtypr).
 *
 * Every function and type in this header is prefixed with @c typr_ / @c Typr
 * to prevent global symbol collisions when linking @c typr.dll or @c libtypr.so.
 *
 * Memory ownership rule: every heap resource returned by a @c typr_* function
 * MUST be released with its matching @c typr_*_destroy or @c typr_*_free
 * function so allocation and deallocation always occur inside the same binary.
 */
#ifndef TYPR_H
#define TYPR_H

#include <typr/export.h>
#include <typr/version.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Opaque Handles ─────────────────────────────────────────────────────────── */

typedef struct TyprEngine TyprEngine;                   ///< Opaque typing engine handle.
typedef struct TyprContentProvider TyprContentProvider; ///< Opaque content provider handle.
typedef struct TyprRepository TyprRepository;           ///< Opaque session repository handle.
typedef struct TyprLogger TyprLogger;                   ///< Opaque logger handle.
typedef struct TyprSnapshot TyprSnapshot;               ///< Opaque owned snapshot handle.

/* ── Enumerations ───────────────────────────────────────────────────────────── */

/** @brief Error codes returned by fallible C API functions. */
typedef enum TyprErrorCode {
    TYPR_OK = 0,
    TYPR_ERROR_INVALID_ARGUMENT,
    TYPR_ERROR_INVALID_MODE,
    TYPR_ERROR_ALREADY_RUNNING,
    TYPR_ERROR_NOT_RUNNING,
    TYPR_ERROR_INVALID_STATE,
    TYPR_ERROR_EMPTY_CONTENT,
    TYPR_ERROR_CONTENT_FAILED,
    TYPR_ERROR_STORAGE_FAILED,
    TYPR_ERROR_FILE_ERROR,
    TYPR_ERROR_NOT_FOUND,
    TYPR_ERROR_UNSUPPORTED,
    TYPR_ERROR_UNKNOWN
} TyprErrorCode;

/** @brief Typing mode controlling keystroke advancement and backspace. */
typedef enum TyprEngineMode {
    TYPR_MODE_STRICT = 0, ///< Incorrect keys do not advance cursor; backspace is a no-op.
    TYPR_MODE_FLOW        ///< Incorrect keys advance cursor; backspace undoes.
} TyprEngineMode;

/** @brief Controls when the session timer starts counting. */
typedef enum TyprTimerStart {
    TYPR_TIMER_ON_START = 0, ///< Start timing immediately in typr_engine_start().
    TYPR_TIMER_ON_FIRST_KEY  ///< Start timing on the first keystroke.
} TyprTimerStart;

/** @brief Operational state of a @ref TyprEngine. */
typedef enum TyprEngineState {
    TYPR_STATE_IDLE = 0,
    TYPR_STATE_RUNNING,
    TYPR_STATE_PAUSED,
    TYPR_STATE_ERROR
} TyprEngineState;

/** @brief Reason why the last typing session ended. */
typedef enum TyprStopCause {
    TYPR_STOP_NONE = 0,
    TYPR_STOP_TIMEOUT,
    TYPR_STOP_FINISHED,
    TYPR_STOP_USER,
    TYPR_STOP_ERROR
} TyprStopCause;

/** @brief Content selection strategy for file and database providers. */
typedef enum TyprContentMode {
    TYPR_CONTENT_SENTENCES = 0,
    TYPR_CONTENT_COMMON_WORDS,
    TYPR_CONTENT_RANDOM_WORDS
} TyprContentMode;

/** @brief Diagnostic log severity levels. */
typedef enum TyprLogLevel {
    TYPR_LOG_DEBUG = 0,
    TYPR_LOG_INFO,
    TYPR_LOG_WARNING,
    TYPR_LOG_ERROR,
    TYPR_LOG_NONE
} TyprLogLevel;

/** @brief Discriminator for @ref TyprEvent notifications. */
typedef enum TyprEventType {
    TYPR_EVENT_STARTED = 0,
    TYPR_EVENT_STOPPED,
    TYPR_EVENT_PAUSED,
    TYPR_EVENT_RESUMED,
    TYPR_EVENT_TIMEOUT,
    TYPR_EVENT_FINISHED,
    TYPR_EVENT_KEYSTROKE,
    TYPR_EVENT_BACKSPACE,
    TYPR_EVENT_SEGMENT_COMPLETED,
    TYPR_EVENT_ERROR
} TyprEventType;

/* ── Value Structs ──────────────────────────────────────────────────────────── */

/** @brief Session metrics snapshot. */
typedef struct TyprSessionStats {
    char timestamp[24];           ///< UTC ISO-8601 timestamp ("YYYY-MM-DDTHH:MM:SS").
    int64_t duration_ms;          ///< Elapsed session time in milliseconds.
    uint32_t correct_keystrokes;  ///< Correctly typed keystrokes.
    uint32_t incorrect_keystrokes;///< Incorrectly typed keystrokes.
    uint32_t total_keystrokes;    ///< Total keystrokes recorded.
    double accuracy;              ///< Accuracy percentage in [0, 100].
    double wpm;                   ///< Accuracy-adjusted words per minute.
    double wpm_raw;               ///< Unadjusted words per minute.
} TyprSessionStats;

/** @brief Persisted session record for @ref TyprRepository operations. */
typedef struct TyprSessionData {
    int64_t id;                   ///< Unique record ID (0 = unsaved).
    char timestamp[24];           ///< UTC ISO-8601 timestamp.
    char mode[16];                ///< Mode label ("strict" or "flow").
    int64_t total_chars;          ///< Total keystrokes recorded.
    int64_t correct_chars;        ///< Correctly typed keystrokes.
    int64_t duration_ms;          ///< Session duration in milliseconds.
    double wpm;                   ///< Adjusted WPM.
    double wpm_raw;               ///< Raw WPM.
    double accuracy;              ///< Accuracy percentage.
} TyprSessionData;

/** @brief Query filters for file and SQLite content providers. */
typedef struct TyprContentQuery {
    TyprContentMode mode;         ///< Selection mode.
    size_t limit;                 ///< Maximum rows/words per chunk (0 = default 300).
    const char* difficulty;       ///< Optional difficulty filter (NULL = all).
    size_t min_word_length;       ///< Minimum word length (0 = unbounded).
    size_t max_word_length;       ///< Maximum word length (0 = unbounded).
} TyprContentQuery;

/** @brief Configuration passed to @ref typr_engine_create(). */
typedef struct TyprEngineConfig {
    TyprEngineMode mode;                   ///< Typing mode.
    uint16_t timeout_seconds;              ///< Session timeout in seconds (0 = unlimited).
    TyprTimerStart timer_start;            ///< When timing begins.
    bool continuous_segments;              ///< Auto-load next chunk on segment completion.
    TyprContentProvider* content_provider; ///< Required content provider.
    TyprRepository* auto_save_repo;        ///< Optional repository for auto-save.
    bool auto_save_enabled;                ///< Enable auto-save on session end.
    TyprLogger* logger;                    ///< Optional logger.
} TyprEngineConfig;

/** @brief Event payload delivered to a @ref TyprEventCallback. */
typedef struct TyprEvent {
    TyprEventType type;       ///< Event discriminator.
    TyprStopCause stop_cause; ///< Valid for TYPR_EVENT_STOPPED.
    TyprErrorCode error_code; ///< Valid for TYPR_EVENT_ERROR.
    uint32_t typed_cp;        ///< Valid for TYPR_EVENT_KEYSTROKE.
    uint32_t expected_cp;     ///< Valid for TYPR_EVENT_KEYSTROKE.
    size_t index;             ///< Cursor/segment index for keystroke, backspace, or segment events.
    bool flag;                ///< Keystroke correctness or backspace erased-error flag.
    TyprSessionStats stats;   ///< Valid for STOPPED, TIMEOUT, FINISHED.
} TyprEvent;

/** @brief Event listener callback signature for @ref typr_engine_on_event(). */
typedef void (*TyprEventCallback)(const TyprEvent* event, void* user_data);

/* ── Diagnostics & Version ──────────────────────────────────────────────────── */

/** @brief Return the runtime library version string (e.g. "0.6.2"). */
TYPR_API const char* typr_version(void);

/** @brief Return a human-readable label for a @ref TyprErrorCode. */
TYPR_API const char* typr_error_to_string(TyprErrorCode code);

/** @brief Return the thread-local diagnostic message from the last failed call on this thread. */
TYPR_API const char* typr_last_error(void);

/* ── Logger ─────────────────────────────────────────────────────────────────── */

TYPR_API TyprLogger* typr_logger_create(TyprLogLevel level, bool enable_stdout);
TYPR_API void typr_logger_destroy(TyprLogger* logger);
TYPR_API void typr_logger_set_level(TyprLogger* logger, TyprLogLevel level);
TYPR_API TyprLogLevel typr_logger_get_level(const TyprLogger* logger);
TYPR_API void typr_logger_log(TyprLogger* logger, TyprLogLevel level, const char* message);
TYPR_API TyprErrorCode typr_logger_add_file(TyprLogger* logger, const char* filepath);
TYPR_API void typr_logger_set_stdout(TyprLogger* logger, bool enable);

/* ── Content Providers ──────────────────────────────────────────────────────── */

TYPR_API TyprContentProvider* typr_content_from_string(const char* text);
TYPR_API TyprContentProvider* typr_content_from_file(const char* filepath, const TyprContentQuery* query);
TYPR_API TyprContentProvider* typr_content_from_sqlite(const char* db_path, const TyprContentQuery* query);
TYPR_API void typr_content_destroy(TyprContentProvider* provider);
TYPR_API void typr_content_reset(TyprContentProvider* provider);
TYPR_API bool typr_content_is_exhausted(const TyprContentProvider* provider);
TYPR_API void typr_content_set_logger(TyprContentProvider* provider, TyprLogger* logger);

/* ── Repository ─────────────────────────────────────────────────────────────── */

TYPR_API TyprRepository* typr_repo_create_memory(void);
TYPR_API TyprRepository* typr_repo_open_sqlite(const char* db_path);
TYPR_API void typr_repo_destroy(TyprRepository* repo);
TYPR_API void typr_repo_set_logger(TyprRepository* repo, TyprLogger* logger);

TYPR_API int64_t typr_repo_save_session(TyprRepository* repo, const TyprSessionData* data);
TYPR_API bool typr_repo_get_session(const TyprRepository* repo, int64_t id, TyprSessionData* out_data);
TYPR_API TyprSessionData* typr_repo_get_all(const TyprRepository* repo, size_t* out_count);
TYPR_API TyprSessionData* typr_repo_get_recent(const TyprRepository* repo, int64_t limit, size_t* out_count);
TYPR_API TyprSessionData* typr_repo_get_by_mode(const TyprRepository* repo, const char* mode, size_t* out_count);
TYPR_API int64_t typr_repo_get_count(const TyprRepository* repo);
TYPR_API bool typr_repo_delete_session(TyprRepository* repo, int64_t id);
TYPR_API TyprErrorCode typr_repo_clear_all(TyprRepository* repo);
TYPR_API bool typr_repo_get_best_wpm(const TyprRepository* repo, TyprSessionData* out_data);
TYPR_API bool typr_repo_get_best_raw_wpm(const TyprRepository* repo, TyprSessionData* out_data);
TYPR_API double typr_repo_get_average_wpm(const TyprRepository* repo);

/**
 * @brief Free a @ref TyprSessionData array returned by @ref typr_repo_get_all,
 *        @ref typr_repo_get_recent, or @ref typr_repo_get_by_mode.
 */
TYPR_API void typr_sessions_free(TyprSessionData* sessions);

/* ── Engine ─────────────────────────────────────────────────────────────────── */

TYPR_API TyprEngine* typr_engine_create(const TyprEngineConfig* config);
TYPR_API void typr_engine_destroy(TyprEngine* engine);

TYPR_API TyprErrorCode typr_engine_start(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_stop(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_pause(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_resume(TyprEngine* engine);
TYPR_API void typr_engine_reset(TyprEngine* engine);
TYPR_API void typr_engine_tick(TyprEngine* engine);

TYPR_API void typr_engine_key_press(TyprEngine* engine, uint32_t codepoint);
TYPR_API void typr_engine_key_press_utf8(TyprEngine* engine, const char* utf8_char);
TYPR_API void typr_engine_backspace(TyprEngine* engine);

TYPR_API TyprEngineState typr_engine_get_state(const TyprEngine* engine);
TYPR_API TyprStopCause typr_engine_get_stop_cause(const TyprEngine* engine);
TYPR_API TyprSessionStats typr_engine_get_stats(const TyprEngine* engine);

TYPR_API void typr_engine_set_mode(TyprEngine* engine, TyprEngineMode mode);
TYPR_API TyprEngineMode typr_engine_get_mode(const TyprEngine* engine);
TYPR_API void typr_engine_set_timeout(TyprEngine* engine, uint16_t timeout_seconds);
TYPR_API uint16_t typr_engine_get_timeout(const TyprEngine* engine);
TYPR_API void typr_engine_set_content_provider(TyprEngine* engine, TyprContentProvider* provider);
TYPR_API void typr_engine_set_auto_save(TyprEngine* engine, TyprRepository* repo, bool enabled);
TYPR_API void typr_engine_set_logger(TyprEngine* engine, TyprLogger* logger);

/**
 * @brief Register an event listener on @p engine.
 * @return Non-zero subscription ID on success, or 0 on failure.
 */
TYPR_API uint64_t typr_engine_on_event(TyprEngine* engine, TyprEventCallback callback, void* user_data);

/** @brief Disconnect a listener previously registered with @ref typr_engine_on_event(). */
TYPR_API void typr_engine_off_event(TyprEngine* engine, uint64_t subscription_id);

/* ── Snapshot ───────────────────────────────────────────────────────────────── */

/** @brief Capture an owned snapshot of @p engine; free with @ref typr_snapshot_destroy(). */
TYPR_API TyprSnapshot* typr_engine_get_snapshot(const TyprEngine* engine);
TYPR_API void typr_snapshot_destroy(TyprSnapshot* snapshot);

TYPR_API const char* typr_snapshot_text(const TyprSnapshot* snapshot);
TYPR_API size_t typr_snapshot_length(const TyprSnapshot* snapshot);
TYPR_API size_t typr_snapshot_cursor_index(const TyprSnapshot* snapshot);
TYPR_API uint32_t typr_snapshot_expected_char(const TyprSnapshot* snapshot);
TYPR_API bool typr_snapshot_is_incorrect_at(const TyprSnapshot* snapshot, size_t index);
TYPR_API TyprSessionStats typr_snapshot_stats(const TyprSnapshot* snapshot);
TYPR_API TyprEngineState typr_snapshot_state(const TyprSnapshot* snapshot);
TYPR_API TyprStopCause typr_snapshot_stop_cause(const TyprSnapshot* snapshot);

#ifdef __cplusplus
}
#endif

#endif // TYPR_H
