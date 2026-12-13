#include <typr.h>
#include <typr.hpp>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

thread_local std::string g_lastError;

void clearLastError() noexcept {
    g_lastError.clear();
}

void setLastError(std::string msg) noexcept {
    g_lastError = std::move(msg);
}

void copyStringToBuffer(const std::string& src, char* dst, size_t dstSize) noexcept {
    if (!dst || dstSize == 0) return;
    const size_t n = std::min(src.size(), dstSize - 1);
    std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

[[nodiscard]] TyprErrorCode toC(typr::ErrorCode code) noexcept {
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

[[nodiscard]] typr::ErrorCode fromC(TyprErrorCode code) noexcept {
    switch (code) {
        case TYPR_OK:                     return typr::ErrorCode::None;
        case TYPR_ERROR_INVALID_ARGUMENT: return typr::ErrorCode::InvalidArgument;
        case TYPR_ERROR_INVALID_MODE:     return typr::ErrorCode::InvalidMode;
        case TYPR_ERROR_ALREADY_RUNNING:  return typr::ErrorCode::AlreadyRunning;
        case TYPR_ERROR_NOT_RUNNING:      return typr::ErrorCode::NotRunning;
        case TYPR_ERROR_INVALID_STATE:    return typr::ErrorCode::InvalidState;
        case TYPR_ERROR_EMPTY_CONTENT:    return typr::ErrorCode::EmptyContent;
        case TYPR_ERROR_CONTENT_FAILED:   return typr::ErrorCode::ContentFailed;
        case TYPR_ERROR_STORAGE_FAILED:   return typr::ErrorCode::StorageFailed;
        case TYPR_ERROR_FILE_ERROR:       return typr::ErrorCode::FileError;
        case TYPR_ERROR_NOT_FOUND:        return typr::ErrorCode::NotFound;
        case TYPR_ERROR_UNSUPPORTED:      return typr::ErrorCode::Unsupported;
        case TYPR_ERROR_UNKNOWN:          return typr::ErrorCode::Unknown;
    }
    return typr::ErrorCode::Unknown;
}

[[nodiscard]] typr::EngineMode fromC(TyprEngineMode m) noexcept {
    return m == TYPR_MODE_FLOW ? typr::EngineMode::Flow : typr::EngineMode::Strict;
}

[[nodiscard]] TyprEngineMode toC(typr::EngineMode m) noexcept {
    return m == typr::EngineMode::Flow ? TYPR_MODE_FLOW : TYPR_MODE_STRICT;
}

[[nodiscard]] typr::TimerStart fromC(TyprTimerStart ts) noexcept {
    return ts == TYPR_TIMER_ON_FIRST_KEY ? typr::TimerStart::OnFirstKey : typr::TimerStart::OnStart;
}

[[nodiscard]] TyprEngineState toC(typr::EngineState s) noexcept {
    switch (s) {
        case typr::EngineState::Idle:    return TYPR_STATE_IDLE;
        case typr::EngineState::Running: return TYPR_STATE_RUNNING;
        case typr::EngineState::Paused:  return TYPR_STATE_PAUSED;
        case typr::EngineState::Error:   return TYPR_STATE_ERROR;
    }
    return TYPR_STATE_ERROR;
}

[[nodiscard]] TyprStopCause toC(typr::StopCause c) noexcept {
    switch (c) {
        case typr::StopCause::None:     return TYPR_STOP_NONE;
        case typr::StopCause::Timeout:  return TYPR_STOP_TIMEOUT;
        case typr::StopCause::Finished: return TYPR_STOP_FINISHED;
        case typr::StopCause::User:     return TYPR_STOP_USER;
        case typr::StopCause::Error:    return TYPR_STOP_ERROR;
    }
    return TYPR_STOP_ERROR;
}

[[nodiscard]] typr::LogLevel fromC(TyprLogLevel lvl) noexcept {
    switch (lvl) {
        case TYPR_LOG_DEBUG:   return typr::LogLevel::Debug;
        case TYPR_LOG_INFO:    return typr::LogLevel::Info;
        case TYPR_LOG_WARNING: return typr::LogLevel::Warning;
        case TYPR_LOG_ERROR:   return typr::LogLevel::Error;
        case TYPR_LOG_NONE:    return typr::LogLevel::None;
    }
    return typr::LogLevel::None;
}

[[nodiscard]] TyprLogLevel toC(typr::LogLevel lvl) noexcept {
    switch (lvl) {
        case typr::LogLevel::Debug:   return TYPR_LOG_DEBUG;
        case typr::LogLevel::Info:    return TYPR_LOG_INFO;
        case typr::LogLevel::Warning: return TYPR_LOG_WARNING;
        case typr::LogLevel::Error:   return TYPR_LOG_ERROR;
        case typr::LogLevel::None:    return TYPR_LOG_NONE;
    }
    return TYPR_LOG_NONE;
}

[[nodiscard]] typr::ContentQuery fromC(const TyprContentQuery* q, typr::ContentMode defaultMode) {
    typr::ContentQuery out{};
    out.mode = defaultMode;
    if (!q) return out;
    switch (q->mode) {
        case TYPR_CONTENT_SENTENCES:    out.mode = typr::ContentMode::Sentences; break;
        case TYPR_CONTENT_COMMON_WORDS: out.mode = typr::ContentMode::CommonWords; break;
        case TYPR_CONTENT_RANDOM_WORDS: out.mode = typr::ContentMode::RandomWords; break;
    }
    if (q->limit > 0) out.limit = q->limit;
    if (q->difficulty && q->difficulty[0] != '\0') {
        out.difficulty = std::string(q->difficulty);
    }
    out.minWordLength = q->min_word_length;
    out.maxWordLength = q->max_word_length;
    return out;
}

[[nodiscard]] TyprSessionStats toC(const typr::SessionStats& s) noexcept {
    TyprSessionStats out{};
    copyStringToBuffer(s.timestamp, out.timestamp, sizeof(out.timestamp));
    out.duration_ms = s.duration.count();
    out.correct_keystrokes = s.correctKeystrokes;
    out.incorrect_keystrokes = s.incorrectKeystrokes;
    out.total_keystrokes = s.totalKeystrokes;
    out.accuracy = s.accuracy;
    out.wpm = s.wpm;
    out.wpm_raw = s.wpmRaw;
    return out;
}

[[nodiscard]] TyprSessionData toC(const typr::SessionData& d) noexcept {
    TyprSessionData out{};
    out.id = d.id;
    copyStringToBuffer(d.timestamp, out.timestamp, sizeof(out.timestamp));
    copyStringToBuffer(d.mode, out.mode, sizeof(out.mode));
    out.total_chars = d.totalChars;
    out.correct_chars = d.correctChars;
    out.duration_ms = d.durationMs;
    out.wpm = d.wpm;
    out.wpm_raw = d.wpmRaw;
    out.accuracy = d.accuracy;
    return out;
}

[[nodiscard]] typr::SessionData fromC(const TyprSessionData& d) {
    typr::SessionData out{};
    out.id = d.id;
    out.timestamp = d.timestamp;
    out.mode = d.mode;
    out.totalChars = d.total_chars;
    out.correctChars = d.correct_chars;
    out.durationMs = d.duration_ms;
    out.wpm = d.wpm;
    out.wpmRaw = d.wpm_raw;
    out.accuracy = d.accuracy;
    return out;
}

[[nodiscard]] TyprSessionData* allocSessionArray(const std::vector<typr::SessionData>& rows, size_t* outCount) {
    if (outCount) *outCount = rows.size();
    if (rows.empty()) return nullptr;
    auto* arr = new TyprSessionData[rows.size()];
    for (size_t i = 0; i < rows.size(); ++i) {
        arr[i] = toC(rows[i]);
    }
    return arr;
}

[[nodiscard]] TyprEvent toC(const typr::Event& ev) noexcept {
    TyprEvent out{};
    std::visit([&out](const auto& e) {
        using T = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<T, typr::StartedEvent>) {
            out.type = TYPR_EVENT_STARTED;
        } else if constexpr (std::is_same_v<T, typr::StoppedEvent>) {
            out.type = TYPR_EVENT_STOPPED;
            out.stop_cause = toC(e.cause);
            out.stats = toC(e.stats);
        } else if constexpr (std::is_same_v<T, typr::PausedEvent>) {
            out.type = TYPR_EVENT_PAUSED;
        } else if constexpr (std::is_same_v<T, typr::ResumedEvent>) {
            out.type = TYPR_EVENT_RESUMED;
        } else if constexpr (std::is_same_v<T, typr::TimeoutEvent>) {
            out.type = TYPR_EVENT_TIMEOUT;
            out.stats = toC(e.stats);
        } else if constexpr (std::is_same_v<T, typr::FinishedEvent>) {
            out.type = TYPR_EVENT_FINISHED;
            out.stats = toC(e.stats);
        } else if constexpr (std::is_same_v<T, typr::KeystrokeEvent>) {
            out.type = TYPR_EVENT_KEYSTROKE;
            out.typed_cp = static_cast<uint32_t>(e.typed);
            out.expected_cp = static_cast<uint32_t>(e.expected);
            out.index = e.index;
            out.flag = e.correct;
        } else if constexpr (std::is_same_v<T, typr::BackspaceEvent>) {
            out.type = TYPR_EVENT_BACKSPACE;
            out.index = e.newIndex;
            out.flag = e.erasedError;
        } else if constexpr (std::is_same_v<T, typr::SegmentCompletedEvent>) {
            out.type = TYPR_EVENT_SEGMENT_COMPLETED;
            out.index = e.segmentIndex;
        } else if constexpr (std::is_same_v<T, typr::ErrorEvent>) {
            out.type = TYPR_EVENT_ERROR;
            out.error_code = toC(e.error.code);
        }
    }, ev);
    return out;
}

} // namespace

struct TyprLogger {
    std::shared_ptr<typr::Logger> ptr;
};

struct TyprContentProvider {
    std::shared_ptr<typr::IContentProvider> ptr;
};

struct TyprRepository {
    std::shared_ptr<typr::IRepository> ptr;
};

struct TyprSnapshot {
    typr::Snapshot data;
};

struct TyprEngine {
    typr::Engine engine;
    uint64_t nextSubId = 1;
    std::unordered_map<uint64_t, typr::CallbackHandle> subscriptions;
};

extern "C" {

const char* typr_version(void) {
    return TYPR_VERSION_STRING;
}

const char* typr_error_to_string(TyprErrorCode code) {
    return typr::toString(fromC(code)).data();
}

const char* typr_last_error(void) {
    return g_lastError.c_str();
}

// ── Logger ───────────────────────────────────────────────────────────────────

TyprLogger* typr_logger_create(TyprLogLevel level, bool enable_stdout) {
    clearLastError();
    return new TyprLogger{typr::Logger::create(fromC(level), enable_stdout)};
}

void typr_logger_destroy(TyprLogger* logger) {
    delete logger;
}

void typr_logger_set_level(TyprLogger* logger, TyprLogLevel level) {
    if (logger && logger->ptr) logger->ptr->setLevel(fromC(level));
}

TyprLogLevel typr_logger_get_level(const TyprLogger* logger) {
    if (!logger || !logger->ptr) return TYPR_LOG_NONE;
    return toC(logger->ptr->level());
}

void typr_logger_log(TyprLogger* logger, TyprLogLevel level, const char* message) {
    if (logger && logger->ptr && message) {
        logger->ptr->log(fromC(level), message);
    }
}

TyprErrorCode typr_logger_add_file(TyprLogger* logger, const char* filepath) {
    clearLastError();
    if (!logger || !logger->ptr || !filepath) {
        setLastError("Null logger or filepath");
        return TYPR_ERROR_INVALID_ARGUMENT;
    }
    const auto res = logger->ptr->addFile(filepath);
    if (!res) {
        setLastError(res.error().message);
        return toC(res.error().code);
    }
    return TYPR_OK;
}

void typr_logger_set_stdout(TyprLogger* logger, bool enable) {
    if (logger && logger->ptr) logger->ptr->setStdoutEnabled(enable);
}

// ── Content Providers ────────────────────────────────────────────────────────

TyprContentProvider* typr_content_from_string(const char* text) {
    clearLastError();
    if (!text) {
        setLastError("Null text");
        return nullptr;
    }
    auto res = typr::makeStringProvider(text);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_from_file(const char* filepath, const TyprContentQuery* query) {
    clearLastError();
    if (!filepath) {
        setLastError("Null filepath");
        return nullptr;
    }
    auto res = typr::makeFileProvider(filepath, fromC(query, typr::ContentMode::Sentences));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprContentProvider{std::move(*res)};
}

TyprContentProvider* typr_content_from_sqlite(const char* db_path, const TyprContentQuery* query) {
    clearLastError();
    if (!db_path) {
        setLastError("Null db_path");
        return nullptr;
    }
    auto res = typr::makeSqliteContentProvider(db_path, fromC(query, typr::ContentMode::CommonWords));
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
    if (!provider || !provider->ptr) return true;
    return provider->ptr->isExhausted();
}

void typr_content_set_logger(TyprContentProvider* provider, TyprLogger* logger) {
    if (provider && provider->ptr) {
        provider->ptr->setLogger(logger ? logger->ptr : nullptr);
    }
}

// ── Repository ───────────────────────────────────────────────────────────────

TyprRepository* typr_repo_create_memory(void) {
    clearLastError();
    return new TyprRepository{typr::makeMemoryRepository()};
}

TyprRepository* typr_repo_open_sqlite(const char* db_path) {
    clearLastError();
    if (!db_path) {
        setLastError("Null db_path");
        return nullptr;
    }
    auto res = typr::openSqliteRepository(db_path);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprRepository{std::move(*res)};
}

void typr_repo_destroy(TyprRepository* repo) {
    delete repo;
}

void typr_repo_set_logger(TyprRepository* repo, TyprLogger* logger) {
    if (repo && repo->ptr) {
        repo->ptr->setLogger(logger ? logger->ptr : nullptr);
    }
}

int64_t typr_repo_save_session(TyprRepository* repo, const TyprSessionData* data) {
    clearLastError();
    if (!repo || !repo->ptr || !data) {
        setLastError("Null repo or session data");
        return -1;
    }
    const auto res = repo->ptr->saveSession(fromC(*data));
    if (!res) {
        setLastError(res.error().message);
        return -1;
    }
    return *res;
}

bool typr_repo_get_session(const TyprRepository* repo, int64_t id, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !out_data) return false;
    const auto res = repo->ptr->getSession(id);
    if (!res) {
        setLastError(res.error().message);
        return false;
    }
    if (!res->has_value()) return false;
    *out_data = toC(**res);
    return true;
}

TyprSessionData* typr_repo_get_all(const TyprRepository* repo, size_t* out_count) {
    clearLastError();
    if (out_count) *out_count = 0;
    if (!repo || !repo->ptr) return nullptr;
    const auto res = repo->ptr->getAll();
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
    const auto res = repo->ptr->getRecent(limit);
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
    const auto res = repo->ptr->getSessionsByMode(mode);
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return allocSessionArray(*res, out_count);
}

int64_t typr_repo_get_count(const TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return 0;
    const auto res = repo->ptr->getCount();
    if (!res) {
        setLastError(res.error().message);
        return 0;
    }
    return *res;
}

bool typr_repo_delete_session(TyprRepository* repo, int64_t id) {
    clearLastError();
    if (!repo || !repo->ptr) return false;
    const auto res = repo->ptr->deleteSession(id);
    if (!res) {
        setLastError(res.error().message);
        return false;
    }
    return *res;
}

TyprErrorCode typr_repo_clear_all(TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return TYPR_ERROR_INVALID_ARGUMENT;
    const auto res = repo->ptr->clearAll();
    if (!res) {
        setLastError(res.error().message);
        return toC(res.error().code);
    }
    return TYPR_OK;
}

bool typr_repo_get_best_wpm(const TyprRepository* repo, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !out_data) return false;
    const auto res = repo->ptr->getBestWpm();
    if (!res || !res->has_value()) return false;
    *out_data = toC(**res);
    return true;
}

bool typr_repo_get_best_raw_wpm(const TyprRepository* repo, TyprSessionData* out_data) {
    clearLastError();
    if (!repo || !repo->ptr || !out_data) return false;
    const auto res = repo->ptr->getBestRawWpm();
    if (!res || !res->has_value()) return false;
    *out_data = toC(**res);
    return true;
}

double typr_repo_get_average_wpm(const TyprRepository* repo) {
    clearLastError();
    if (!repo || !repo->ptr) return 0.0;
    const auto res = repo->ptr->getAverageWpm();
    return res ? *res : 0.0;
}

void typr_sessions_free(TyprSessionData* sessions) {
    delete[] sessions;
}

// ── Engine ───────────────────────────────────────────────────────────────────

TyprEngine* typr_engine_create(const TyprEngineConfig* config) {
    clearLastError();
    if (!config || !config->content_provider || !config->content_provider->ptr) {
        setLastError("Invalid TyprEngineConfig or null content_provider");
        return nullptr;
    }

    typr::EngineConfig cfg{};
    cfg.mode = fromC(config->mode);
    cfg.timeout = std::chrono::seconds{config->timeout_seconds};
    cfg.timerStart = fromC(config->timer_start);
    cfg.continuousSegments = config->continuous_segments;
    cfg.contentProvider = config->content_provider->ptr;
    cfg.autoSaveRepo = config->auto_save_repo ? config->auto_save_repo->ptr : nullptr;
    cfg.autoSaveEnabled = config->auto_save_enabled;
    cfg.logger = config->logger ? config->logger->ptr : nullptr;

    auto res = typr::Engine::create(std::move(cfg));
    if (!res) {
        setLastError(res.error().message);
        return nullptr;
    }
    return new TyprEngine{std::move(*res), 1, {}};
}

void typr_engine_destroy(TyprEngine* engine) {
    delete engine;
}

TyprErrorCode typr_engine_start(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    const auto res = engine->engine.start();
    if (!res) {
        setLastError(res.error().message);
        return toC(res.error().code);
    }
    return TYPR_OK;
}

TyprErrorCode typr_engine_stop(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    const auto res = engine->engine.stop();
    if (!res) {
        setLastError(res.error().message);
        return toC(res.error().code);
    }
    return TYPR_OK;
}

TyprErrorCode typr_engine_pause(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    const auto res = engine->engine.pause();
    if (!res) {
        setLastError(res.error().message);
        return toC(res.error().code);
    }
    return TYPR_OK;
}

TyprErrorCode typr_engine_resume(TyprEngine* engine) {
    clearLastError();
    if (!engine) return TYPR_ERROR_INVALID_ARGUMENT;
    const auto res = engine->engine.resume();
    if (!res) {
        setLastError(res.error().message);
        return toC(res.error().code);
    }
    return TYPR_OK;
}

void typr_engine_reset(TyprEngine* engine) {
    if (engine) engine->engine.reset();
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

TyprEngineState typr_engine_get_state(const TyprEngine* engine) {
    return engine ? toC(engine->engine.state()) : TYPR_STATE_ERROR;
}

TyprStopCause typr_engine_get_stop_cause(const TyprEngine* engine) {
    return engine ? toC(engine->engine.stopCause()) : TYPR_STOP_ERROR;
}

TyprSessionStats typr_engine_get_stats(const TyprEngine* engine) {
    return engine ? toC(engine->engine.stats()) : TyprSessionStats{};
}

void typr_engine_set_mode(TyprEngine* engine, TyprEngineMode mode) {
    if (engine) engine->engine.setMode(fromC(mode));
}

TyprEngineMode typr_engine_get_mode(const TyprEngine* engine) {
    return engine ? toC(engine->engine.mode()) : TYPR_MODE_STRICT;
}

void typr_engine_set_timeout(TyprEngine* engine, uint16_t timeout_seconds) {
    if (engine) engine->engine.setTimeout(std::chrono::seconds{timeout_seconds});
}

uint16_t typr_engine_get_timeout(const TyprEngine* engine) {
    return engine ? static_cast<uint16_t>(engine->engine.timeout().count()) : 0u;
}

void typr_engine_set_content_provider(TyprEngine* engine, TyprContentProvider* provider) {
    if (engine) {
        engine->engine.setContentProvider(provider ? provider->ptr : nullptr);
    }
}

void typr_engine_set_auto_save(TyprEngine* engine, TyprRepository* repo, bool enabled) {
    if (engine) {
        engine->engine.setAutoSave(repo ? repo->ptr : nullptr, enabled);
    }
}

void typr_engine_set_logger(TyprEngine* engine, TyprLogger* logger) {
    if (engine) {
        engine->engine.setLogger(logger ? logger->ptr : nullptr);
    }
}

uint64_t typr_engine_on_event(TyprEngine* engine, TyprEventCallback callback, void* user_data) {
    if (!engine || !callback) return 0;
    const uint64_t id = engine->nextSubId++;
    auto handle = engine->engine.onEvent([callback, user_data](const typr::Event& ev) {
        const TyprEvent cEv = toC(ev);
        callback(&cEv, user_data);
    });
    engine->subscriptions.emplace(id, std::move(handle));
    return id;
}

void typr_engine_off_event(TyprEngine* engine, uint64_t subscription_id) {
    if (!engine || subscription_id == 0) return;
    engine->subscriptions.erase(subscription_id);
}

// ── Snapshot ─────────────────────────────────────────────────────────────────

TyprSnapshot* typr_engine_get_snapshot(const TyprEngine* engine) {
    if (!engine) return nullptr;
    return new TyprSnapshot{engine->engine.snapshot()};
}

void typr_snapshot_destroy(TyprSnapshot* snapshot) {
    delete snapshot;
}

const char* typr_snapshot_text(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->data.text.c_str() : "";
}

size_t typr_snapshot_length(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->data.length() : 0;
}

size_t typr_snapshot_cursor_index(const TyprSnapshot* snapshot) {
    return snapshot ? snapshot->data.cursorIndex : 0;
}

uint32_t typr_snapshot_expected_char(const TyprSnapshot* snapshot) {
    return snapshot ? static_cast<uint32_t>(snapshot->data.expectedChar) : 0u;
}

bool typr_snapshot_is_incorrect_at(const TyprSnapshot* snapshot, size_t index) {
    return snapshot ? snapshot->data.isIncorrectAt(index) : false;
}

TyprSessionStats typr_snapshot_stats(const TyprSnapshot* snapshot) {
    return snapshot ? toC(snapshot->data.stats) : TyprSessionStats{};
}

TyprEngineState typr_snapshot_state(const TyprSnapshot* snapshot) {
    return snapshot ? toC(snapshot->data.state) : TYPR_STATE_ERROR;
}

TyprStopCause typr_snapshot_stop_cause(const TyprSnapshot* snapshot) {
    return snapshot ? toC(snapshot->data.stopCause) : TYPR_STOP_ERROR;
}

} // extern "C"
