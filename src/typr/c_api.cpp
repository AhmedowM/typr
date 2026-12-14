#include <typr.h>
#include <typr.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

thread_local std::string g_lastError;

void setLastError(std::string_view msg) {
    g_lastError.assign(msg);
}

void clearLastError() {
    g_lastError.clear();
}

void copyStr(char* dst, size_t dstSize, std::string_view src) noexcept {
    if (!dst || dstSize == 0) return;
    const size_t n = std::min(dstSize - 1, src.size());
    std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

[[nodiscard]] TyprErrorCode toCError(typr::ErrorCode code) noexcept {
    switch (code) {
        case typr::ErrorCode::None:            return TYPR_OK;
        case typr::ErrorCode::InvalidArgument: return TYPR_ERROR_INVALID_ARGUMENT;
        case typr::ErrorCode::InvalidMode:     return TYPR_ERROR_INVALID_MODE;
        case typr::ErrorCode::AlreadyRunning:  return TYPR_ERROR_ALREADY_RUNNING;
        case typr::ErrorCode::NotRunning:      return TYPR_ERROR_NOT_RUNNING;
        case typr::ErrorCode::InvalidState:    return TYPR_ERROR_INVALID_STATE;
        case typr::ErrorCode::EmptyContent:    return TYPR_ERROR_EMPTY_CONTENT;
        case typr::ErrorCode::ContentFailed:   return TYPR_ERROR_CONTENT_FAILED;
        case typr::ErrorCode::StorageFailed:   return TYPR_ERROR_STORAGE_FAILED;
        case typr::ErrorCode::FileError:       return TYPR_ERROR_FILE_ERROR;
        case typr::ErrorCode::NotFound:        return TYPR_ERROR_NOT_FOUND;
        case typr::ErrorCode::Unsupported:     return TYPR_ERROR_UNSUPPORTED;
        case typr::ErrorCode::Unknown:         return TYPR_ERROR_UNKNOWN;
    }
    return TYPR_ERROR_UNKNOWN;
}

[[nodiscard]] TyprLogLevel toCLogLevel(typr::LogLevel lvl) noexcept {
    switch (lvl) {
        case typr::LogLevel::Debug: return TYPR_LOG_DEBUG;
        case typr::LogLevel::Info:  return TYPR_LOG_INFO;
        case typr::LogLevel::Warn:  return TYPR_LOG_WARN;
        case typr::LogLevel::Error: return TYPR_LOG_ERROR;
    }
    return TYPR_LOG_INFO;
}

[[nodiscard]] typr::LogSink makeLogSink(TyprLogCallback cb, void* userData) {
    if (!cb) return {};
    return [cb, userData](typr::LogLevel lvl, std::string_view msg) {
        const std::string copy(msg);
        cb(toCLogLevel(lvl), copy.c_str(), userData);
    };
}

[[nodiscard]] typr::TestMode fromCTestMode(TyprTestMode m) noexcept {
    switch (m.kind) {
        case TYPR_TEST_TIME:  return typr::TestMode::time(std::chrono::seconds{m.duration_seconds});
        case TYPR_TEST_WORDS: return typr::TestMode::words(m.word_count);
        case TYPR_TEST_QUOTE: return typr::TestMode::quote();
        case TYPR_TEST_ZEN:   return typr::TestMode::zen();
    }
    return typr::TestMode::words(25);
}

[[nodiscard]] TyprTestMode toCTestMode(const typr::TestMode& m) noexcept {
    TyprTestMode out{};
    switch (m.kind) {
        case typr::TestModeKind::Time:  out.kind = TYPR_TEST_TIME; break;
        case typr::TestModeKind::Words: out.kind = TYPR_TEST_WORDS; break;
        case typr::TestModeKind::Quote: out.kind = TYPR_TEST_QUOTE; break;
        case typr::TestModeKind::Zen:   out.kind = TYPR_TEST_ZEN; break;
    }
    out.duration_seconds = static_cast<uint32_t>(std::max<int64_t>(0, m.duration.count()));
    out.word_count = m.wordCount;
    return out;
}

[[nodiscard]] typr::StopOnError fromCStopOnError(TyprStopOnError p) noexcept {
    switch (p) {
        case TYPR_STOP_ON_ERROR_OFF:    return typr::StopOnError::Off;
        case TYPR_STOP_ON_ERROR_LETTER: return typr::StopOnError::Letter;
        case TYPR_STOP_ON_ERROR_WORD:   return typr::StopOnError::Word;
    }
    return typr::StopOnError::Off;
}

[[nodiscard]] TyprStopOnError toCStopOnError(typr::StopOnError p) noexcept {
    switch (p) {
        case typr::StopOnError::Off:    return TYPR_STOP_ON_ERROR_OFF;
        case typr::StopOnError::Letter: return TYPR_STOP_ON_ERROR_LETTER;
        case typr::StopOnError::Word:   return TYPR_STOP_ON_ERROR_WORD;
    }
    return TYPR_STOP_ON_ERROR_OFF;
}

[[nodiscard]] typr::ConfidenceMode fromCConfidence(TyprConfidenceMode m) noexcept {
    switch (m) {
        case TYPR_CONFIDENCE_OFF: return typr::ConfidenceMode::Off;
        case TYPR_CONFIDENCE_ON:  return typr::ConfidenceMode::On;
        case TYPR_CONFIDENCE_MAX: return typr::ConfidenceMode::Max;
    }
    return typr::ConfidenceMode::Off;
}

[[nodiscard]] TyprConfidenceMode toCConfidence(typr::ConfidenceMode m) noexcept {
    switch (m) {
        case typr::ConfidenceMode::Off: return TYPR_CONFIDENCE_OFF;
        case typr::ConfidenceMode::On:  return TYPR_CONFIDENCE_ON;
        case typr::ConfidenceMode::Max: return TYPR_CONFIDENCE_MAX;
    }
    return TYPR_CONFIDENCE_OFF;
}

[[nodiscard]] TyprEngineState toCState(typr::EngineState s) noexcept {
    switch (s) {
        case typr::EngineState::Idle:     return TYPR_STATE_IDLE;
        case typr::EngineState::Ready:    return TYPR_STATE_READY;
        case typr::EngineState::Running:  return TYPR_STATE_RUNNING;
        case typr::EngineState::Paused:   return TYPR_STATE_PAUSED;
        case typr::EngineState::Finished: return TYPR_STATE_FINISHED;
        case typr::EngineState::Error:    return TYPR_STATE_ERROR;
    }
    return TYPR_STATE_IDLE;
}

[[nodiscard]] TyprFinishReason toCFinishReason(typr::FinishReason r) noexcept {
    switch (r) {
        case typr::FinishReason::None:      return TYPR_FINISH_NONE;
        case typr::FinishReason::Completed: return TYPR_FINISH_COMPLETED;
        case typr::FinishReason::TimedOut:  return TYPR_FINISH_TIMED_OUT;
        case typr::FinishReason::Stopped:   return TYPR_FINISH_STOPPED;
        case typr::FinishReason::Failed:    return TYPR_FINISH_FAILED;
        case typr::FinishReason::Error:     return TYPR_FINISH_ERROR;
    }
    return TYPR_FINISH_NONE;
}

[[nodiscard]] TyprCharState toCCharState(typr::CharState s) noexcept {
    switch (s) {
        case typr::CharState::Pending:   return TYPR_CHAR_PENDING;
        case typr::CharState::Correct:   return TYPR_CHAR_CORRECT;
        case typr::CharState::Incorrect: return TYPR_CHAR_INCORRECT;
        case typr::CharState::Extra:     return TYPR_CHAR_EXTRA;
        case typr::CharState::Missed:    return TYPR_CHAR_MISSED;
    }
    return TYPR_CHAR_PENDING;
}

[[nodiscard]] typr::ContentQuery fromCQuery(const TyprContentQuery* q) {
    typr::ContentQuery out{};
    if (!q) return out;
    switch (q->mode) {
        case TYPR_CONTENT_SENTENCES:    out.mode = typr::ContentMode::Sentences; break;
        case TYPR_CONTENT_COMMON_WORDS: out.mode = typr::ContentMode::CommonWords; break;
        case TYPR_CONTENT_RANDOM_WORDS: out.mode = typr::ContentMode::RandomWords; break;
    }
    out.limit = q->limit > 0 ? q->limit : 300;
    if (q->difficulty && *q->difficulty != '\0') {
        out.difficulty = std::string(q->difficulty);
    }
    out.minWordLength = q->min_word_length;
    out.maxWordLength = q->max_word_length;
    return out;
}

[[nodiscard]] TyprSessionStats toCStats(const typr::SessionStats& s) noexcept {
    TyprSessionStats out{};
    copyStr(out.timestamp, sizeof(out.timestamp), s.timestamp);
    out.duration_ms = s.duration.count();
    out.chars.correct = s.chars.correct;
    out.chars.incorrect = s.chars.incorrect;
    out.chars.extra = s.chars.extra;
    out.chars.missed = s.chars.missed;
    out.correct_keystrokes = s.correctKeystrokes;
    out.incorrect_keystrokes = s.incorrectKeystrokes;
    out.total_keystrokes = s.totalKeystrokes;
    out.accuracy = s.accuracy;
    out.wpm = s.wpm;
    out.wpm_raw = s.wpmRaw;
    out.consistency = s.consistency;
    return out;
}

[[nodiscard]] TyprSessionData toCSessionData(const typr::SessionData& d) noexcept {
    TyprSessionData out{};
    out.id = d.id;
    copyStr(out.timestamp, sizeof(out.timestamp), d.timestamp);
    copyStr(out.mode, sizeof(out.mode), d.mode);
    out.correct_chars = d.correctChars;
    out.incorrect_chars = d.incorrectChars;
    out.extra_chars = d.extraChars;
    out.missed_chars = d.missedChars;
    out.duration_ms = d.durationMs;
    out.wpm = d.wpm;
    out.wpm_raw = d.wpmRaw;
    out.accuracy = d.accuracy;
    out.consistency = d.consistency;
    return out;
}

[[nodiscard]] typr::SessionData fromCSessionData(const TyprSessionData& d) {
    typr::SessionData out{};
    out.id = d.id;
    out.timestamp = d.timestamp;
    out.mode = d.mode;
    out.correctChars = d.correct_chars;
    out.incorrectChars = d.incorrect_chars;
    out.extraChars = d.extra_chars;
    out.missedChars = d.missed_chars;
    out.durationMs = d.duration_ms;
    out.wpm = d.wpm;
    out.wpmRaw = d.wpm_raw;
    out.accuracy = d.accuracy;
    out.consistency = d.consistency;
    return out;
}

[[nodiscard]] TyprSessionData* allocSessionArray(const std::vector<typr::SessionData>& vec, size_t* outCount) noexcept {
    if (outCount) *outCount = vec.size();
    if (vec.empty()) return nullptr;
    auto* arr = static_cast<TyprSessionData*>(std::malloc(vec.size() * sizeof(TyprSessionData)));
    if (!arr) {
        if (outCount) *outCount = 0;
        setLastError("Out of memory allocating TyprSessionData array");
        return nullptr;
    }
    for (size_t i = 0; i < vec.size(); ++i) {
        arr[i] = toCSessionData(vec[i]);
    }
    return arr;
}

} // namespace

// ── Opaque Handle Definitions ────────────────────────────────────────────────

struct TyprContentProvider {
    std::shared_ptr<typr::IContentProvider> ptr;
};

struct TyprRepository {
    std::shared_ptr<typr::IRepository> ptr;
};

struct TyprSnapshot {
    typr::Snapshot snap;
    typr::SessionStats fullStats;
};

struct TyprEngine {
    typr::Engine engine;
    uint64_t nextSubId = 1;
    std::unordered_map<uint64_t, typr::CallbackHandle> subscriptions;

    explicit TyprEngine(typr::Engine e) noexcept : engine(std::move(e)) {}
};

extern "C" {

// ── Diagnostics & Version ────────────────────────────────────────────────────

const char* typr_version(void) {
    return TYPR_VERSION_STRING;
}

const char* typr_error_to_string(TyprErrorCode code) {
    switch (code) {
        case TYPR_OK:                     return "ok";
        case TYPR_ERROR_INVALID_ARGUMENT: return "invalid_argument";
        case TYPR_ERROR_INVALID_MODE:     return "invalid_mode";
        case TYPR_ERROR_ALREADY_RUNNING:  return "already_running";
        case TYPR_ERROR_NOT_RUNNING:      return "not_running";
        case TYPR_ERROR_INVALID_STATE:    return "invalid_state";
        case TYPR_ERROR_EMPTY_CONTENT:    return "empty_content";
        case TYPR_ERROR_CONTENT_FAILED:   return "content_failed";
        case TYPR_ERROR_STORAGE_FAILED:   return "storage_failed";
        case TYPR_ERROR_FILE_ERROR:       return "file_error";
        case TYPR_ERROR_NOT_FOUND:        return "not_found";
        case TYPR_ERROR_UNSUPPORTED:      return "unsupported";
        case TYPR_ERROR_UNKNOWN:          return "unknown";
    }
    return "unknown";
}

const char* typr_last_error(void) {
    return g_lastError.c_str();
}

// ── Content Providers ────────────────────────────────────────────────────────

TyprContentProvider* typr_content_from_string(const char* text) {
    clearLastError();
    if (!text) {
        setLastError("text is NULL");
        return nullptr;
    }
    auto res = typr::makeStringProvider(text);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_from_quote(const char* text, const char* source, const char* author) {
    clearLastError();
    if (!text) {
        setLastError("text is NULL");
        return nullptr;
    }
    std::optional<typr::QuoteMeta> meta;
    if ((source && *source != '\0') || (author && *author != '\0')) {
        meta = typr::QuoteMeta{source ? source : "", author ? author : ""};
    }
    auto res = typr::makeStringProvider(text, std::move(meta));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_from_file(const char* filepath, const TyprContentQuery* query) {
    clearLastError();
    if (!filepath) {
        setLastError("filepath is NULL");
        return nullptr;
    }
    auto res = typr::makeFileProvider(filepath, fromCQuery(query));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_from_json(const char* json_path, const TyprContentQuery* query) {
    clearLastError();
    if (!json_path) {
        setLastError("json_path is NULL");
        return nullptr;
    }
    auto res = typr::makeJsonContentProvider(json_path, fromCQuery(query));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_from_json_string(const char* json_text, const TyprContentQuery* query) {
    clearLastError();
    if (!json_text) {
        setLastError("json_text is NULL");
        return nullptr;
    }
    auto res = typr::makeJsonStringContentProvider(json_text, fromCQuery(query));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_weak_keys(
    TyprContentProvider* base,
    const uint32_t* target_codepoints,
    size_t count) {
    clearLastError();
    if (!base || !base->ptr) {
        setLastError("base provider is NULL");
        return nullptr;
    }
    std::vector<char32_t> keys;
    if (target_codepoints && count > 0) {
        keys.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            keys.push_back(static_cast<char32_t>(target_codepoints[i]));
        }
    }
    auto res = typr::makeWeakKeyProvider(base->ptr, std::move(keys));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

void typr_content_destroy(TyprContentProvider* provider) {
    delete provider;
}

void typr_content_reset(TyprContentProvider* provider) {
    if (provider && provider->ptr) provider->ptr->reset();
}

bool typr_content_is_exhausted(const TyprContentProvider* provider) {
    return provider && provider->ptr ? provider->ptr->isExhausted() : true;
}

void typr_content_set_log_callback(TyprContentProvider* provider, TyprLogCallback cb, void* user_data) {
    if (provider && provider->ptr) {
        provider->ptr->setLogSink(makeLogSink(cb, user_data));
    }
}

// ── Repository ───────────────────────────────────────────────────────────────

TyprRepository* typr_repo_create_memory(void) {
    clearLastError();
    return new TyprRepository{typr::makeMemoryRepository()};
}

TyprRepository* typr_repo_open_json(const char* dir_path) {
    clearLastError();
    if (!dir_path) {
        setLastError("dir_path is NULL");
        return nullptr;
    }
    auto res = typr::openJsonRepository(dir_path);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprRepository{std::move(*res)};
}

void typr_repo_destroy(TyprRepository* repo) {
    delete repo;
}

void typr_repo_set_log_callback(TyprRepository* repo, TyprLogCallback cb, void* user_data) {
    if (repo && repo->ptr) {
        repo->ptr->setLogSink(makeLogSink(cb, user_data));
    }
}

int64_t typr_repo_save_session(TyprRepository* repo, const TyprSessionData* data) {
    clearLastError();
    if (!repo || !repo->ptr || !data) {
        setLastError("repo or data is NULL");
        return -1;
    }
    auto res = repo->ptr->saveSession(fromCSessionData(*data));
    if (!res) {
        setLastError(res.error().message);
        return -1;
    }
    return *res;
}

bool typr_repo_get_session(const TyprRepository* repo, int64_t id, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !out_data) return false;
    auto res = repo->ptr->getSession(id);
    if (!res) {
        setLastError(res.error().message);
        return false;
    }
    if (!res->has_value()) return false;
    *out_data = toCSessionData(**res);
    return true;
}

TyprSessionData* typr_repo_get_all(const TyprRepository* repo, size_t* out_count) {
    clearLastError();
    if (out_count) *out_count = 0;
    if (!repo || !repo->ptr) return nullptr;
    auto res = repo->ptr->getAll();
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return allocSessionArray(*res, out_count);
}

TyprSessionData* typr_repo_get_recent(const TyprRepository* repo, int64_t limit, size_t* out_count) {
    clearLastError();
    if (out_count) *out_count = 0;
    if (!repo || !repo->ptr) return nullptr;
    auto res = repo->ptr->getRecent(limit);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return allocSessionArray(*res, out_count);
}

TyprSessionData* typr_repo_get_by_mode(const TyprRepository* repo, const char* mode, size_t* out_count) {
    clearLastError();
    if (out_count) *out_count = 0;
    if (!repo || !repo->ptr || !mode) return nullptr;
    auto res = repo->ptr->getSessionsByMode(mode);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return allocSessionArray(*res, out_count);
}

int64_t typr_repo_get_count(const TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return -1;
    auto res = repo->ptr->getCount();
    if (!res) {
        setLastError(res.error().message);
        return -1;
    }
    return *res;
}

bool typr_repo_delete_session(TyprRepository* repo, int64_t id) {
    clearLastError();
    if (!repo || !repo->ptr) return false;
    auto res = repo->ptr->deleteSession(id);
    if (!res) {
        setLastError(res.error().message);
        return false;
    }
    return *res;
}

TyprErrorCode typr_repo_clear_all(TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = repo->ptr->clearAll();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

bool typr_repo_get_best_wpm(const TyprRepository* repo, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !out_data) return false;
    auto res = repo->ptr->getBestWpm();
    if (!res || !res->has_value()) return false;
    *out_data = toCSessionData(**res);
    return true;
}

bool typr_repo_get_best_wpm_by_mode(const TyprRepository* repo, const char* mode, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !mode || !out_data) return false;
    auto res = repo->ptr->getBestWpmByMode(mode);
    if (!res || !res->has_value()) return false;
    *out_data = toCSessionData(**res);
    return true;
}

bool typr_repo_get_best_raw_wpm(const TyprRepository* repo, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !out_data) return false;
    auto res = repo->ptr->getBestRawWpm();
    if (!res || !res->has_value()) return false;
    *out_data = toCSessionData(**res);
    return true;
}

double typr_repo_get_average_wpm(const TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return 0.0;
    auto res = repo->ptr->getAverageWpm();
    return res ? *res : 0.0;
}

void typr_sessions_free(TyprSessionData* sessions) {
    std::free(sessions);
}

TyprErrorCode typr_repo_record_key_stats(
    TyprRepository* repo,
    const TyprKeyStat* stats,
    size_t count) {
    clearLastError();
    if (!repo || !repo->ptr) return TYPR_ERROR_INVALID_ARGUMENT;
    if (!stats || count == 0) return TYPR_OK;
    std::vector<typr::KeyStat> vec;
    vec.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        vec.push_back(typr::KeyStat{
            static_cast<char32_t>(stats[i].codepoint),
            stats[i].hits,
            stats[i].misses,
            stats[i].total_latency_ms,
        });
    }
    auto res = repo->ptr->recordKeyStats(vec);
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

TyprKeyStat* typr_repo_get_key_stats(const TyprRepository* repo, size_t* out_count) {
    clearLastError();
    if (out_count) *out_count = 0;
    if (!repo || !repo->ptr) return nullptr;
    auto res = repo->ptr->getKeyStats();
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    if (out_count) *out_count = res->size();
    if (res->empty()) return nullptr;
    auto* arr = static_cast<TyprKeyStat*>(std::malloc(res->size() * sizeof(TyprKeyStat)));
    if (!arr) {
        if (out_count) *out_count = 0;
        setLastError("Out of memory allocating TyprKeyStat array");
        return nullptr;
    }
    for (size_t i = 0; i < res->size(); ++i) {
        const auto& k = (*res)[i];
        arr[i] = TyprKeyStat{static_cast<uint32_t>(k.codepoint), k.hits, k.misses, k.totalLatencyMs};
    }
    return arr;
}

TyprErrorCode typr_repo_clear_key_stats(TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = repo->ptr->clearKeyStats();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

void typr_key_stats_free(TyprKeyStat* stats) {
    std::free(stats);
}

// ── Engine ───────────────────────────────────────────────────────────────────

TyprEngine* typr_engine_create(const TyprEngineConfig* config) {
    clearLastError();
    if (!config) {
        setLastError("config is NULL");
        return nullptr;
    }

    typr::EngineConfig cfg{};
    cfg.testMode = fromCTestMode(config->test_mode);
    cfg.stopOnError = fromCStopOnError(config->stop_on_error);
    cfg.confidenceMode = fromCConfidence(config->confidence_mode);
    cfg.rules = typr::SessionRules{
        config->rules.min_wpm,
        config->rules.min_accuracy,
        config->rules.sudden_death,
    };
    cfg.modifiers = typr::TextModifiers{
        config->modifiers.punctuation,
        config->modifiers.numbers,
        config->modifiers.seed,
    };
    cfg.maxExtraChars = config->max_extra_chars > 0 ? config->max_extra_chars : 20;
    if (config->content_provider) cfg.contentProvider = config->content_provider->ptr;
    if (config->auto_save_repo) cfg.autoSaveRepo = config->auto_save_repo->ptr;
    cfg.autoSaveEnabled = config->auto_save_enabled;
    cfg.logSink = makeLogSink(config->log_callback, config->log_user_data);

    auto res = typr::Engine::create(std::move(cfg));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprEngine(std::move(*res));
}

void typr_engine_destroy(TyprEngine* engine) {
    delete engine;
}

TyprErrorCode typr_engine_start(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = engine->engine.start();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

TyprErrorCode typr_engine_stop(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = engine->engine.stop();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

TyprErrorCode typr_engine_pause(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = engine->engine.pause();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

TyprErrorCode typr_engine_resume(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = engine->engine.resume();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

void typr_engine_reset(TyprEngine* engine) {
    if (engine) engine->engine.reset();
}

TyprErrorCode typr_engine_restart(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    auto res = engine->engine.restart();
    if (!res) {
        setLastError(res.error().message);
        return toCError(res.error().code);
    }
    return TYPR_OK;
}

void typr_engine_tick(TyprEngine* engine) {
    if (engine) engine->engine.tick();
}

void typr_engine_key_press(TyprEngine* engine, uint32_t codepoint) {
    if (engine) engine->engine.keyPress(static_cast<char32_t>(codepoint));
}

void typr_engine_key_press_utf8(TyprEngine* engine, const char* utf8_char) {
    if (engine && utf8_char) engine->engine.keyPressUtf8(utf8_char);
}

void typr_engine_backspace(TyprEngine* engine) {
    if (engine) engine->engine.backspacePress();
}

void typr_engine_backspace_word(TyprEngine* engine) {
    if (engine) engine->engine.backspaceWord();
}

TyprEngineState typr_engine_get_state(const TyprEngine* engine) {
    return engine ? toCState(engine->engine.state()) : TYPR_STATE_IDLE;
}

TyprFinishReason typr_engine_get_finish_reason(const TyprEngine* engine) {
    return engine ? toCFinishReason(engine->engine.finishReason()) : TYPR_FINISH_NONE;
}

int64_t typr_engine_remaining_ms(const TyprEngine* engine) {
    return engine ? engine->engine.remainingTime().count() : 0;
}

TyprSessionStats typr_engine_get_stats(const TyprEngine* engine) {
    return engine ? toCStats(engine->engine.stats()) : TyprSessionStats{};
}

void typr_engine_set_test_mode(TyprEngine* engine, TyprTestMode mode) {
    if (engine) {
        if (auto res = engine->engine.setTestMode(fromCTestMode(mode)); !res) {
            setLastError(res.error().message);
        }
    }
}

TyprTestMode typr_engine_get_test_mode(const TyprEngine* engine) {
    return engine ? toCTestMode(engine->engine.testMode()) : TyprTestMode{};
}

void typr_engine_set_stop_on_error(TyprEngine* engine, TyprStopOnError policy) {
    if (engine) engine->engine.setStopOnError(fromCStopOnError(policy));
}

TyprStopOnError typr_engine_get_stop_on_error(const TyprEngine* engine) {
    return engine ? toCStopOnError(engine->engine.stopOnError()) : TYPR_STOP_ON_ERROR_OFF;
}

void typr_engine_set_confidence_mode(TyprEngine* engine, TyprConfidenceMode mode) {
    if (engine) engine->engine.setConfidenceMode(fromCConfidence(mode));
}

TyprConfidenceMode typr_engine_get_confidence_mode(const TyprEngine* engine) {
    return engine ? toCConfidence(engine->engine.confidenceMode()) : TYPR_CONFIDENCE_OFF;
}

void typr_engine_set_modifiers(TyprEngine* engine, TyprTextModifiers modifiers) {
    if (engine) {
        if (auto res = engine->engine.setModifiers(typr::TextModifiers{
            modifiers.punctuation,
            modifiers.numbers,
            modifiers.seed,
        }); !res) {
            setLastError(res.error().message);
        }
    }
}

TyprTextModifiers typr_engine_get_modifiers(const TyprEngine* engine) {
    if (!engine) return TyprTextModifiers{};
    const auto& m = engine->engine.modifiers();
    return TyprTextModifiers{m.punctuation, m.numbers, m.seed};
}

void typr_engine_set_rules(TyprEngine* engine, TyprSessionRules rules) {
    if (engine) {
        engine->engine.setRules(typr::SessionRules{
            rules.min_wpm,
            rules.min_accuracy,
            rules.sudden_death,
        });
    }
}

TyprSessionRules typr_engine_get_rules(const TyprEngine* engine) {
    if (!engine) return TyprSessionRules{};
    const auto& r = engine->engine.rules();
    return TyprSessionRules{r.minWpm, r.minAccuracy, r.suddenDeath};
}

void typr_engine_set_content_provider(TyprEngine* engine, TyprContentProvider* provider) {
    if (engine) {
        if (auto res = engine->engine.setContentProvider(provider ? provider->ptr : nullptr); !res) {
            setLastError(res.error().message);
        }
    }
}

void typr_engine_set_auto_save(TyprEngine* engine, TyprRepository* repo, bool enabled) {
    if (engine) {
        engine->engine.setAutoSave(repo ? repo->ptr : nullptr, enabled);
    }
}

void typr_engine_set_log_callback(TyprEngine* engine, TyprLogCallback cb, void* user_data) {
    if (engine) {
        engine->engine.setLogSink(makeLogSink(cb, user_data));
    }
}

uint64_t typr_engine_on_event(TyprEngine* engine, TyprEventCallback callback, void* user_data) {
    if (!engine || !callback) return 0;
    auto handle = engine->engine.onEvent([callback, user_data](const typr::Event& ev) {
        TyprEvent cev{};
        std::visit(Overloaded{
            [&](const typr::ReadyEvent&)   { cev.type = TYPR_EVENT_READY; },
            [&](const typr::StartedEvent&) { cev.type = TYPR_EVENT_STARTED; },
            [&](const typr::PausedEvent&)  { cev.type = TYPR_EVENT_PAUSED; },
            [&](const typr::ResumedEvent&) { cev.type = TYPR_EVENT_RESUMED; },
            [&](const typr::FinishedEvent& e) {
                cev.type = TYPR_EVENT_FINISHED;
                cev.finish_reason = toCFinishReason(e.reason);
                cev.stats = toCStats(e.stats);
            },
            [&](const typr::KeystrokeEvent& e) {
                cev.type = TYPR_EVENT_KEYSTROKE;
                cev.typed_cp = static_cast<uint32_t>(e.typed);
                cev.expected_cp = static_cast<uint32_t>(e.expected);
                cev.word_index = e.wordIndex;
                cev.char_index = e.charIndex;
                cev.flag = e.correct;
                cev.is_extra = e.isExtra;
            },
            [&](const typr::WordCompletedEvent& e) {
                cev.type = TYPR_EVENT_WORD_COMPLETED;
                cev.word_index = e.wordIndex;
                cev.flag = e.correct;
            },
            [&](const typr::BackspaceEvent& e) {
                cev.type = TYPR_EVENT_BACKSPACE;
                cev.word_index = e.wordIndex;
                cev.char_index = e.charIndex;
                cev.flag = e.erasedWord;
            },
            [&](const typr::ErrorEvent& e) {
                cev.type = TYPR_EVENT_ERROR;
                cev.error_code = toCError(e.error.code);
            },
        }, ev);
        callback(&cev, user_data);
    });
    const uint64_t id = engine->nextSubId++;
    engine->subscriptions.emplace(id, std::move(handle));
    return id;
}

void typr_engine_off_event(TyprEngine* engine, uint64_t subscription_id) {
    if (engine) {
        engine->subscriptions.erase(subscription_id);
    }
}

// ── Snapshot ─────────────────────────────────────────────────────────────────

TyprSnapshot* typr_engine_get_snapshot(const TyprEngine* engine) {
    if (!engine) return nullptr;
    return new TyprSnapshot{engine->engine.snapshot(), engine->engine.stats()};
}

void typr_snapshot_destroy(TyprSnapshot* snapshot) {
    delete snapshot;
}

size_t typr_snapshot_word_count(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->snap.words.size() : 0;
}

size_t typr_snapshot_active_word_index(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->snap.activeWordIndex : 0;
}

size_t typr_snapshot_active_char_index(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->snap.activeCharIndex : 0;
}

const char* typr_snapshot_word_target(const TyprSnapshot* snapshot, size_t word_index) {
    if (!snapshot || word_index >= snapshot->snap.words.size()) return "";
    return snapshot->snap.words[word_index].targetUtf8.c_str();
}

const char* typr_snapshot_word_typed(const TyprSnapshot* snapshot, size_t word_index) {
    if (!snapshot || word_index >= snapshot->snap.words.size()) return "";
    return snapshot->snap.words[word_index].typedUtf8.c_str();
}

size_t typr_snapshot_word_display_length(const TyprSnapshot* snapshot, size_t word_index) {
    if (!snapshot || word_index >= snapshot->snap.words.size()) return 0;
    return snapshot->snap.words[word_index].displayLength();
}

TyprCharState typr_snapshot_word_char_state(const TyprSnapshot* snapshot, size_t word_index, size_t char_index) {
    if (!snapshot || word_index >= snapshot->snap.words.size()) return TYPR_CHAR_PENDING;
    return toCCharState(snapshot->snap.words[word_index].charStateAt(char_index));
}

bool typr_snapshot_word_is_completed(const TyprSnapshot* snapshot, size_t word_index) {
    if (!snapshot || word_index >= snapshot->snap.words.size()) return false;
    return snapshot->snap.words[word_index].completed;
}

bool typr_snapshot_word_is_correct(const TyprSnapshot* snapshot, size_t word_index) {
    if (!snapshot || word_index >= snapshot->snap.words.size()) return false;
    return snapshot->snap.words[word_index].isCorrect();
}

const char* typr_snapshot_quote_source(const TyprSnapshot* snapshot) {
    if (!snapshot || !snapshot->snap.quote.has_value()) return "";
    return snapshot->snap.quote->source.c_str();
}

const char* typr_snapshot_quote_author(const TyprSnapshot* snapshot) {
    if (!snapshot || !snapshot->snap.quote.has_value()) return "";
    return snapshot->snap.quote->author.c_str();
}

TyprSessionStats typr_snapshot_stats(const TyprSnapshot* snapshot) {
    return snapshot ? toCStats(snapshot->fullStats) : TyprSessionStats{};
}

TyprEngineState typr_snapshot_state(const TyprSnapshot* snapshot) {
    return snapshot ? toCState(snapshot->snap.state) : TYPR_STATE_IDLE;
}

TyprFinishReason typr_snapshot_finish_reason(const TyprSnapshot* snapshot) {
    return snapshot ? toCFinishReason(snapshot->snap.finishReason) : TYPR_FINISH_NONE;
}

size_t typr_snapshot_timeline_count(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->fullStats.timeline.size() : 0;
}

TyprTimelineSample typr_snapshot_timeline_at(const TyprSnapshot* snapshot, size_t index) {
    if (!snapshot || index >= snapshot->fullStats.timeline.size()) return TyprTimelineSample{};
    const auto& t = snapshot->fullStats.timeline[index];
    return TyprTimelineSample{t.second, t.wpm, t.rawWpm, t.errors};
}

size_t typr_snapshot_key_stat_count(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->fullStats.keyStats.size() : 0;
}

TyprKeyStat typr_snapshot_key_stat_at(const TyprSnapshot* snapshot, size_t index) {
    if (!snapshot || index >= snapshot->fullStats.keyStats.size()) return TyprKeyStat{};
    const auto& k = snapshot->fullStats.keyStats[index];
    return TyprKeyStat{static_cast<uint32_t>(k.codepoint), k.hits, k.misses, k.totalLatencyMs};
}

} // extern "C"
