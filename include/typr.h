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

/** @brief Primary test mode determining what content is typed and what finishes a session. */
typedef enum TyprTestModeKind {
    TYPR_TEST_TIME = 0, ///< Fixed countdown duration; refills words continuously.
    TYPR_TEST_WORDS,    ///< Fixed word count; finishes on the last word.
    TYPR_TEST_QUOTE,    ///< Single quote/passage with optional attribution metadata.
    TYPR_TEST_ZEN       ///< Free-form typing with no target text.
} TyprTestModeKind;

/** @brief Error advancement policy (Monkeytype-compatible). */
typedef enum TyprStopOnError {
    TYPR_STOP_ON_ERROR_OFF = 0, ///< Incorrect keys advance; Space advances past any word.
    TYPR_STOP_ON_ERROR_LETTER,  ///< Incorrect keys do not advance the caret.
    TYPR_STOP_ON_ERROR_WORD     ///< Space cannot advance past an erroneous/incomplete word.
} TyprStopOnError;

/** @brief Backspace restriction policy (Monkeytype-compatible). */
typedef enum TyprConfidenceMode {
    TYPR_CONFIDENCE_OFF = 0, ///< Free backspacing including previous erroneous words.
    TYPR_CONFIDENCE_ON,      ///< Backspace allowed within active word only.
    TYPR_CONFIDENCE_MAX      ///< Backspace completely disabled.
} TyprConfidenceMode;

/** @brief Algebraic operational state of a @ref TyprEngine. */
typedef enum TyprEngineState {
    TYPR_STATE_IDLE = 0,
    TYPR_STATE_READY,
    TYPR_STATE_RUNNING,
    TYPR_STATE_PAUSED,
    TYPR_STATE_FINISHED,
    TYPR_STATE_ERROR
} TyprEngineState;

/** @brief Reason why a typing session finished. */
typedef enum TyprFinishReason {
    TYPR_FINISH_NONE = 0,
    TYPR_FINISH_COMPLETED,
    TYPR_FINISH_TIMED_OUT,
    TYPR_FINISH_STOPPED,
    TYPR_FINISH_FAILED,
    TYPR_FINISH_ERROR
} TyprFinishReason;

/** @brief Evaluation state of a single character slot inside a word. */
typedef enum TyprCharState {
    TYPR_CHAR_PENDING = 0,
    TYPR_CHAR_CORRECT,
    TYPR_CHAR_INCORRECT,
    TYPR_CHAR_EXTRA,
    TYPR_CHAR_MISSED
} TyprCharState;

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
    TYPR_LOG_WARN,
    TYPR_LOG_ERROR
} TyprLogLevel;

/** @brief Discriminator for @ref TyprEvent notifications. */
typedef enum TyprEventType {
    TYPR_EVENT_READY = 0,
    TYPR_EVENT_STARTED,
    TYPR_EVENT_PAUSED,
    TYPR_EVENT_RESUMED,
    TYPR_EVENT_FINISHED,
    TYPR_EVENT_KEYSTROKE,
    TYPR_EVENT_WORD_COMPLETED,
    TYPR_EVENT_BACKSPACE,
    TYPR_EVENT_ERROR
} TyprEventType;

/* ── Value Structs ──────────────────────────────────────────────────────────── */

/** @brief Four-way Monkeytype character breakdown. */
typedef struct TyprCharStats {
    uint32_t correct;
    uint32_t incorrect;
    uint32_t extra;
    uint32_t missed;
} TyprCharStats;

/** @brief One-second telemetry sample for WPM/error graphs. */
typedef struct TyprTimelineSample {
    uint32_t second;
    double wpm;
    double raw_wpm;
    uint32_t errors;
} TyprTimelineSample;

/** @brief Per-codepoint accuracy and inter-keystroke latency telemetry. */
typedef struct TyprKeyStat {
    uint32_t codepoint;
    uint32_t hits;
    uint32_t misses;
    double total_latency_ms;
} TyprKeyStat;

/** @brief Session metrics summary. */
typedef struct TyprSessionStats {
    char timestamp[24];            ///< UTC ISO-8601 timestamp ("YYYY-MM-DDTHH:MM:SS").
    int64_t duration_ms;           ///< Active elapsed typing time in milliseconds.
    TyprCharStats chars;           ///< Four-way character breakdown.
    uint32_t correct_keystrokes;   ///< Matching keystrokes.
    uint32_t incorrect_keystrokes; ///< Mistyped keystrokes.
    uint32_t total_keystrokes;     ///< Total keystrokes recorded.
    double accuracy;               ///< Accuracy percentage in [0, 100].
    double wpm;                    ///< Net WPM.
    double wpm_raw;                ///< Raw WPM.
    double consistency;            ///< WPM consistency percentage in [0, 100].
} TyprSessionStats;

/** @brief Persisted session record for @ref TyprRepository operations. */
typedef struct TyprSessionData {
    int64_t id;             ///< Unique record ID (0 = unsaved).
    char timestamp[24];     ///< UTC ISO-8601 timestamp.
    char mode[24];          ///< Canonical mode label (e.g. "time:30", "words:25", "quote", "zen").
    int64_t correct_chars;  ///< Correct characters.
    int64_t incorrect_chars;///< Incorrect characters.
    int64_t extra_chars;    ///< Extra overflow characters.
    int64_t missed_chars;   ///< Missed skipped characters.
    int64_t duration_ms;    ///< Session duration in milliseconds.
    double wpm;             ///< Net WPM.
    double wpm_raw;         ///< Raw WPM.
    double accuracy;        ///< Accuracy percentage.
    double consistency;     ///< Consistency percentage.
} TyprSessionData;

/** @brief Orthogonal test mode specification. */
typedef struct TyprTestMode {
    TyprTestModeKind kind;     ///< Mode kind.
    uint32_t duration_seconds; ///< Countdown duration when kind == TYPR_TEST_TIME.
    size_t word_count;         ///< Target word count when kind == TYPR_TEST_WORDS.
} TyprTestMode;

/** @brief Modifiers applied to generated word streams. */
typedef struct TyprTextModifiers {
    bool punctuation; ///< Inject capitalization and punctuation.
    bool numbers;     ///< Inject realistic numbers.
    uint64_t seed;    ///< Deterministic PRNG seed (0 = random).
} TyprTextModifiers;

/** @brief Query filters for file and JSON content providers. */
typedef struct TyprContentQuery {
    TyprContentMode mode;   ///< Selection mode.
    size_t limit;           ///< Maximum rows/words per chunk (0 = default 300).
    const char* difficulty; ///< Optional difficulty filter (NULL = all).
    size_t min_word_length; ///< Minimum word length (0 = unbounded).
    size_t max_word_length; ///< Maximum word length (0 = unbounded).
} TyprContentQuery;

/** @brief Lightweight log callback signature. */
typedef void (*TyprLogCallback)(TyprLogLevel level, const char* message, void* user_data);

/** @brief Optional challenge rules that fail a session when breached. */
typedef struct TyprSessionRules {
    double min_wpm;      ///< Fail if net WPM drops below threshold after 3s grace period (0 = off).
    double min_accuracy; ///< Fail if accuracy drops below threshold after 5 keystrokes (0 = off).
    bool sudden_death;   ///< Fail immediately on first wrong keystroke (Master mode).
} TyprSessionRules;

/** @brief Configuration passed to @ref typr_engine_create(). */
typedef struct TyprEngineConfig {
    TyprTestMode test_mode;                ///< Orthogonal test mode.
    TyprStopOnError stop_on_error;         ///< Error advancement policy.
    TyprConfidenceMode confidence_mode;    ///< Backspace restriction policy.
    TyprSessionRules rules;                ///< Optional challenge fail rules.
    TyprTextModifiers modifiers;           ///< Punctuation / numbers modifiers.
    size_t max_extra_chars;                ///< Max overflow chars per word (0 = default 20).
    TyprContentProvider* content_provider; ///< Content provider (NULL allowed for Zen mode).
    TyprRepository* auto_save_repo;        ///< Optional repository for auto-save.
    bool auto_save_enabled;                ///< Auto-save on completion/timeout/stop.
    TyprLogCallback log_callback;          ///< Optional log callback.
    void* log_user_data;                   ///< User pointer forwarded to @ref log_callback.
} TyprEngineConfig;

/** @brief Event payload delivered to a @ref TyprEventCallback. */
typedef struct TyprEvent {
    TyprEventType type;            ///< Event discriminator.
    TyprFinishReason finish_reason;///< Valid for TYPR_EVENT_FINISHED.
    TyprErrorCode error_code;      ///< Valid for TYPR_EVENT_ERROR.
    uint32_t typed_cp;             ///< Valid for TYPR_EVENT_KEYSTROKE.
    uint32_t expected_cp;          ///< Valid for TYPR_EVENT_KEYSTROKE.
    size_t word_index;             ///< Word index for keystroke, word-completed, or backspace events.
    size_t char_index;             ///< Character index for keystroke or backspace events.
    bool flag;                     ///< Correctness (keystroke/word) or erased_word (backspace).
    bool is_extra;                 ///< Valid for TYPR_EVENT_KEYSTROKE.
    TyprSessionStats stats;        ///< Valid for TYPR_EVENT_FINISHED.
} TyprEvent;

/** @brief Event listener callback signature for @ref typr_engine_on_event(). */
typedef void (*TyprEventCallback)(const TyprEvent* event, void* user_data);

/* ── Diagnostics & Version ──────────────────────────────────────────────────── */

TYPR_API const char* typr_version(void);
TYPR_API const char* typr_error_to_string(TyprErrorCode code);
TYPR_API const char* typr_last_error(void);

/* ── Content Providers ──────────────────────────────────────────────────────── */

TYPR_API TyprContentProvider* typr_content_from_string(const char* text);
TYPR_API TyprContentProvider* typr_content_from_quote(const char* text, const char* source, const char* author);
TYPR_API TyprContentProvider* typr_content_from_file(const char* filepath, const TyprContentQuery* query);
TYPR_API TyprContentProvider* typr_content_from_json(const char* json_path, const TyprContentQuery* query);
TYPR_API TyprContentProvider* typr_content_from_json_string(const char* json_text, const TyprContentQuery* query);
TYPR_API TyprContentProvider* typr_content_weak_keys(
    TyprContentProvider* base,
    const uint32_t* target_codepoints,
    size_t count);
TYPR_API void typr_content_destroy(TyprContentProvider* provider);
TYPR_API void typr_content_reset(TyprContentProvider* provider);
TYPR_API bool typr_content_is_exhausted(const TyprContentProvider* provider);
TYPR_API void typr_content_set_log_callback(TyprContentProvider* provider, TyprLogCallback cb, void* user_data);

/* ── Repository ─────────────────────────────────────────────────────────────── */

TYPR_API TyprRepository* typr_repo_create_memory(void);
TYPR_API TyprRepository* typr_repo_open_json(const char* dir_path);
TYPR_API void typr_repo_destroy(TyprRepository* repo);
TYPR_API void typr_repo_set_log_callback(TyprRepository* repo, TyprLogCallback cb, void* user_data);

TYPR_API int64_t typr_repo_save_session(TyprRepository* repo, const TyprSessionData* data);
TYPR_API bool typr_repo_get_session(const TyprRepository* repo, int64_t id, TyprSessionData* out_data);
TYPR_API TyprSessionData* typr_repo_get_all(const TyprRepository* repo, size_t* out_count);
TYPR_API TyprSessionData* typr_repo_get_recent(const TyprRepository* repo, int64_t limit, size_t* out_count);
TYPR_API TyprSessionData* typr_repo_get_by_mode(const TyprRepository* repo, const char* mode, size_t* out_count);
TYPR_API int64_t typr_repo_get_count(const TyprRepository* repo);
TYPR_API bool typr_repo_delete_session(TyprRepository* repo, int64_t id);
TYPR_API TyprErrorCode typr_repo_clear_all(TyprRepository* repo);
TYPR_API bool typr_repo_get_best_wpm(const TyprRepository* repo, TyprSessionData* out_data);
TYPR_API bool typr_repo_get_best_wpm_by_mode(const TyprRepository* repo, const char* mode, TyprSessionData* out_data);
TYPR_API bool typr_repo_get_best_raw_wpm(const TyprRepository* repo, TyprSessionData* out_data);
TYPR_API double typr_repo_get_average_wpm(const TyprRepository* repo);
TYPR_API void typr_sessions_free(TyprSessionData* sessions);

TYPR_API TyprErrorCode typr_repo_record_key_stats(
    TyprRepository* repo,
    const TyprKeyStat* stats,
    size_t count);
TYPR_API TyprKeyStat* typr_repo_get_key_stats(const TyprRepository* repo, size_t* out_count);
TYPR_API TyprErrorCode typr_repo_clear_key_stats(TyprRepository* repo);
TYPR_API void typr_key_stats_free(TyprKeyStat* stats);

/* ── Engine ─────────────────────────────────────────────────────────────────── */

TYPR_API TyprEngine* typr_engine_create(const TyprEngineConfig* config);
TYPR_API void typr_engine_destroy(TyprEngine* engine);

TYPR_API TyprErrorCode typr_engine_start(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_stop(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_pause(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_resume(TyprEngine* engine);
TYPR_API void typr_engine_reset(TyprEngine* engine);
TYPR_API TyprErrorCode typr_engine_restart(TyprEngine* engine);
TYPR_API void typr_engine_tick(TyprEngine* engine);

TYPR_API void typr_engine_key_press(TyprEngine* engine, uint32_t codepoint);
TYPR_API void typr_engine_key_press_utf8(TyprEngine* engine, const char* utf8_char);
TYPR_API void typr_engine_backspace(TyprEngine* engine);
TYPR_API void typr_engine_backspace_word(TyprEngine* engine);

TYPR_API TyprEngineState typr_engine_get_state(const TyprEngine* engine);
TYPR_API TyprFinishReason typr_engine_get_finish_reason(const TyprEngine* engine);
TYPR_API int64_t typr_engine_remaining_ms(const TyprEngine* engine);
TYPR_API TyprSessionStats typr_engine_get_stats(const TyprEngine* engine);

TYPR_API void typr_engine_set_test_mode(TyprEngine* engine, TyprTestMode mode);
TYPR_API TyprTestMode typr_engine_get_test_mode(const TyprEngine* engine);
TYPR_API void typr_engine_set_stop_on_error(TyprEngine* engine, TyprStopOnError policy);
TYPR_API TyprStopOnError typr_engine_get_stop_on_error(const TyprEngine* engine);
TYPR_API void typr_engine_set_confidence_mode(TyprEngine* engine, TyprConfidenceMode mode);
TYPR_API TyprConfidenceMode typr_engine_get_confidence_mode(const TyprEngine* engine);
TYPR_API void typr_engine_set_modifiers(TyprEngine* engine, TyprTextModifiers modifiers);
TYPR_API TyprTextModifiers typr_engine_get_modifiers(const TyprEngine* engine);
TYPR_API void typr_engine_set_rules(TyprEngine* engine, TyprSessionRules rules);
TYPR_API TyprSessionRules typr_engine_get_rules(const TyprEngine* engine);
TYPR_API void typr_engine_set_content_provider(TyprEngine* engine, TyprContentProvider* provider);
TYPR_API void typr_engine_set_auto_save(TyprEngine* engine, TyprRepository* repo, bool enabled);
TYPR_API void typr_engine_set_log_callback(TyprEngine* engine, TyprLogCallback cb, void* user_data);

TYPR_API uint64_t typr_engine_on_event(TyprEngine* engine, TyprEventCallback callback, void* user_data);
TYPR_API void typr_engine_off_event(TyprEngine* engine, uint64_t subscription_id);

/* ── Snapshot ───────────────────────────────────────────────────────────────── */

TYPR_API TyprSnapshot* typr_engine_get_snapshot(const TyprEngine* engine);
TYPR_API void typr_snapshot_destroy(TyprSnapshot* snapshot);

TYPR_API size_t typr_snapshot_word_count(const TyprSnapshot* snapshot);
TYPR_API size_t typr_snapshot_active_word_index(const TyprSnapshot* snapshot);
TYPR_API size_t typr_snapshot_active_char_index(const TyprSnapshot* snapshot);
TYPR_API const char* typr_snapshot_word_target(const TyprSnapshot* snapshot, size_t word_index);
TYPR_API const char* typr_snapshot_word_typed(const TyprSnapshot* snapshot, size_t word_index);
TYPR_API size_t typr_snapshot_word_display_length(const TyprSnapshot* snapshot, size_t word_index);
TYPR_API TyprCharState typr_snapshot_word_char_state(const TyprSnapshot* snapshot, size_t word_index, size_t char_index);
TYPR_API bool typr_snapshot_word_is_completed(const TyprSnapshot* snapshot, size_t word_index);
TYPR_API bool typr_snapshot_word_is_correct(const TyprSnapshot* snapshot, size_t word_index);

TYPR_API const char* typr_snapshot_quote_source(const TyprSnapshot* snapshot);
TYPR_API const char* typr_snapshot_quote_author(const TyprSnapshot* snapshot);

TYPR_API TyprSessionStats typr_snapshot_stats(const TyprSnapshot* snapshot);
TYPR_API TyprEngineState typr_snapshot_state(const TyprSnapshot* snapshot);
TYPR_API TyprFinishReason typr_snapshot_finish_reason(const TyprSnapshot* snapshot);

TYPR_API size_t typr_snapshot_timeline_count(const TyprSnapshot* snapshot);
TYPR_API TyprTimelineSample typr_snapshot_timeline_at(const TyprSnapshot* snapshot, size_t index);

TYPR_API size_t typr_snapshot_key_stat_count(const TyprSnapshot* snapshot);
TYPR_API TyprKeyStat typr_snapshot_key_stat_at(const TyprSnapshot* snapshot, size_t index);

#ifdef __cplusplus
}
#endif

#endif // TYPR_H
