/**
 * @file engine.hpp
 * @brief Core typing session state machine (@ref typr::Engine) with PIMPL ABI isolation.
 */
#pragma once

#include <typr/clock.hpp>
#include <typr/content.hpp>
#include <typr/error.hpp>
#include <typr/event.hpp>
#include <typr/export.h>
#include <typr/logger.hpp>
#include <typr/repository.hpp>
#include <typr/snapshot.hpp>
#include <typr/stats.hpp>

#include <chrono>
#include <memory>
#include <string_view>

namespace typr {

/**
 * @brief Keystroke validation and cursor advancement mode.
 */
enum class EngineMode {
    Strict = 0, ///< Incorrect keys do not advance the cursor; backspace is a no-op.
    Flow        ///< Incorrect keys advance the cursor and mark the position; backspace undoes.
};

/**
 * @brief Controls when the session timer begins counting.
 */
enum class TimerStart {
    OnStart = 0, ///< Timer starts immediately when @ref Engine::start() succeeds.
    OnFirstKey   ///< Timer starts on the first keystroke processed after @ref Engine::start().
};

/**
 * @brief Convert an @ref EngineMode to its lowercase string ("strict" or "flow").
 */
[[nodiscard]] TYPR_API std::string_view toString(EngineMode mode) noexcept;

/**
 * @brief Parse a case-insensitive string ("strict" or "flow") into an @ref EngineMode.
 */
[[nodiscard]] TYPR_API Result<EngineMode> engineModeFromString(std::string_view text);

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Configuration parameters passed to @ref Engine::create().
 */
struct TYPR_API EngineConfig {
    EngineMode mode = EngineMode::Strict;                  ///< Typing mode (Strict or Flow).
    std::chrono::seconds timeout{0};                       ///< Session timeout (0 = unlimited).
    TimerStart timerStart = TimerStart::OnStart;           ///< When the session timer begins.
    bool continuousSegments = false;                       ///< Auto-load next chunk on segment end.
    std::shared_ptr<IContentProvider> contentProvider;     ///< Required content source.
    std::shared_ptr<IRepository> autoSaveRepo;             ///< Optional repository for auto-save.
    bool autoSaveEnabled = false;                          ///< Persist finished/stopped/timed-out sessions.
    std::shared_ptr<ILogger> logger;                       ///< Optional diagnostic logger.
    std::shared_ptr<IClock> clock;                         ///< Optional monotonic clock (defaults to @ref SteadyClock).
};

/**
 * @brief Core UTF-8 typing session engine.
 *
 * Manages session lifecycle, keystroke validation, per-codepoint error tracking,
 * monotonic timing, real-time WPM/accuracy metrics, typed event dispatch, and
 * optional auto-save persistence.
 *
 * @note @ref Engine is single-threaded; callers must externally synchronize
 *       concurrent access to the same instance. Non-copyable, movable.
 */
class TYPR_API Engine {
public:
    /**
     * @brief Validate @p config and construct an @ref Engine instance.
     * @param config Engine configuration (@ref EngineConfig::contentProvider must be non-null).
     * @return Initialized @ref Engine, or @ref ErrorCode::InvalidArgument.
     */
    [[nodiscard]] static Result<Engine> create(EngineConfig config);

    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    Engine(Engine&&) noexcept;
    Engine& operator=(Engine&&) noexcept;

    // ── Lifecycle ────────────────────────────────────────────────────────────

    /**
     * @brief Load initial content and transition to @ref EngineState::Running.
     * @return Empty result on success, @ref ErrorCode::AlreadyRunning if active,
     *         or @ref ErrorCode::EmptyContent / @ref ErrorCode::ContentFailed on load error.
     */
    [[nodiscard]] Result<void> start();

    /**
     * @brief Stop an active session (user-initiated), auto-saving if enabled.
     * @return Empty result on success (also succeeds as a no-op if already finished/timed out),
     *         or @ref ErrorCode::NotRunning.
     */
    [[nodiscard]] Result<void> stop();

    /**
     * @brief Pause a running session, freezing the monotonic timer.
     * @return Empty result on success, or @ref ErrorCode::NotRunning.
     */
    [[nodiscard]] Result<void> pause();

    /**
     * @brief Resume a paused session.
     * @return Empty result on success, or @ref ErrorCode::NotRunning if not paused.
     */
    [[nodiscard]] Result<void> resume();

    /**
     * @brief Reset the engine to a clean @ref EngineState::Idle state, clearing session data.
     */
    void reset();

    /**
     * @brief Advance the session timer and trigger timeout handling if expired.
     */
    void tick();

    // ── Keystroke Input ──────────────────────────────────────────────────────

    /**
     * @brief Process a single Unicode codepoint keystroke.
     * @param codepoint Typed Unicode scalar value.
     */
    void keyPress(char32_t codepoint);

    /**
     * @brief Convenience overload for ASCII keystrokes.
     * @param ch Typed ASCII character.
     */
    void keyPress(char ch);

    /**
     * @brief Process the first UTF-8 codepoint from @p utf8Char (useful with TUI frameworks like FTXUI).
     * @param utf8Char UTF-8 encoded character string.
     */
    void keyPressUtf8(std::string_view utf8Char);

    /**
     * @brief Process a backspace press (moves cursor back in Flow mode; no-op in Strict mode).
     */
    void backspacePress();

    // ── State & Statistics Queries ───────────────────────────────────────────

    [[nodiscard]] EngineState state() const noexcept;
    [[nodiscard]] StopCause stopCause() const noexcept;

    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] bool isPaused() const noexcept;
    [[nodiscard]] bool isIdle() const noexcept;
    [[nodiscard]] bool isError() const noexcept;
    [[nodiscard]] bool isCompleted() const noexcept;
    [[nodiscard]] bool isTimedOut() const noexcept;
    [[nodiscard]] bool isStopped() const noexcept;
    [[nodiscard]] bool wasStopped() const noexcept;

    /**
     * @brief Compute up-to-date session statistics.
     */
    [[nodiscard]] SessionStats stats() const;

    /**
     * @brief Return a zero-copy @ref SnapshotView of the current session state.
     * @warning The returned view is invalidated by subsequent mutating calls on this @ref Engine.
     */
    [[nodiscard]] SnapshotView snapshotView() const;

    /**
     * @brief Return a self-contained owned @ref Snapshot copy of the current session state.
     */
    [[nodiscard]] Snapshot snapshot() const;

    // ── Configuration ────────────────────────────────────────────────────────

    [[nodiscard]] EngineMode mode() const noexcept;
    void setMode(EngineMode mode) noexcept;

    [[nodiscard]] std::chrono::seconds timeout() const noexcept;
    void setTimeout(std::chrono::seconds timeout) noexcept;

    [[nodiscard]] TimerStart timerStart() const noexcept;
    void setTimerStart(TimerStart timerStart) noexcept;

    [[nodiscard]] bool continuousSegments() const noexcept;
    void setContinuousSegments(bool enabled) noexcept;

    void setContentProvider(std::shared_ptr<IContentProvider> provider);
    void setAutoSave(std::shared_ptr<IRepository> repo, bool enabled);
    void setLogger(std::shared_ptr<ILogger> logger);

    // ── Events ───────────────────────────────────────────────────────────────

    /**
     * @brief Subscribe to all typed @ref Event notifications emitted by this engine.
     * @param callback Invoked synchronously when events occur.
     * @return RAII @ref CallbackHandle that unsubscribes on destruction.
     */
    [[nodiscard]] CallbackHandle onEvent(EventCallback callback);

private:
    struct Impl;
    explicit Engine(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> m_impl;
};

TYPR_MSVC_WARNING_POP

} // namespace typr
