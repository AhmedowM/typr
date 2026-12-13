/**
 * @file engine.hpp
 * @brief Core word-based typing session state machine (@ref typr::Engine) with PIMPL ABI isolation.
 */
#pragma once

#include <typr/clock.hpp>
#include <typr/content.hpp>
#include <typr/error.hpp>
#include <typr/event.hpp>
#include <typr/export.h>
#include <typr/log.hpp>
#include <typr/repository.hpp>
#include <typr/snapshot.hpp>
#include <typr/stats.hpp>

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace typr {

/**
 * @brief Primary test mode determining what content is typed and what finishes a session.
 */
enum class TestModeKind {
    Time = 0, ///< Fixed-duration countdown; refills words continuously until time expires.
    Words,    ///< Fixed word count; finishes when the final word is completed.
    Quote,    ///< Single quote/passage with optional @ref QuoteMeta attribution.
    Zen       ///< Free-form typing with no target text; finishes on @ref Engine::stop().
};

/**
 * @brief Error-handling policy during active typing (Monkeytype-compatible).
 */
enum class StopOnError {
    Off = 0, ///< Incorrect keys advance the caret; Space always advances past the current word.
    Letter,  ///< Incorrect keys do not advance the caret (strict character progression).
    Word     ///< Space cannot advance past a word while it is incomplete or contains errors.
};

/**
 * @brief Backspace restriction policy (Monkeytype-compatible).
 */
enum class ConfidenceMode {
    Off = 0, ///< Backspace works freely, including returning to previous erroneous words.
    On,      ///< Backspace works inside the current word, but cannot return to previous words.
    Max      ///< Backspace and @ref Engine::backspaceWord() are completely disabled.
};

/** @brief Convert a @ref TestModeKind to its canonical lowercase string. */
[[nodiscard]] TYPR_API std::string_view toString(TestModeKind kind) noexcept;

/** @brief Convert a @ref StopOnError policy to its canonical lowercase string. */
[[nodiscard]] TYPR_API std::string_view toString(StopOnError policy) noexcept;

/** @brief Convert a @ref ConfidenceMode policy to its canonical lowercase string. */
[[nodiscard]] TYPR_API std::string_view toString(ConfidenceMode mode) noexcept;

/** @brief Parse a case-insensitive string ("off", "letter", "word") into @ref StopOnError. */
[[nodiscard]] TYPR_API Result<StopOnError> stopOnErrorFromString(std::string_view text);

/** @brief Parse a case-insensitive string ("off", "on", "max") into @ref ConfidenceMode. */
[[nodiscard]] TYPR_API Result<ConfidenceMode> confidenceModeFromString(std::string_view text);

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Value type describing the active test mode and its target parameter.
 */
struct TYPR_API TestMode {
    TestModeKind kind = TestModeKind::Words; ///< Mode kind.
    std::chrono::seconds duration{30};       ///< Countdown duration when @ref kind is @c Time.
    size_t wordCount = 25;                   ///< Target word count when @ref kind is @c Words.

    /** @brief Construct a @c Time mode (e.g. 15s, 30s, 60s). */
    [[nodiscard]] static constexpr TestMode time(std::chrono::seconds secs) noexcept {
        return TestMode{TestModeKind::Time, secs, 0};
    }

    /** @brief Construct a @c Words mode (e.g. 10, 25, 50, 100 words). */
    [[nodiscard]] static constexpr TestMode words(size_t count) noexcept {
        return TestMode{TestModeKind::Words, std::chrono::seconds{0}, count};
    }

    /** @brief Construct a @c Quote mode. */
    [[nodiscard]] static constexpr TestMode quote() noexcept {
        return TestMode{TestModeKind::Quote, std::chrono::seconds{0}, 0};
    }

    /** @brief Construct a @c Zen mode. */
    [[nodiscard]] static constexpr TestMode zen() noexcept {
        return TestMode{TestModeKind::Zen, std::chrono::seconds{0}, 0};
    }

    /** @brief Format a canonical persistence label (e.g. "time:30", "words:25", "quote", "zen"). */
    [[nodiscard]] std::string label() const;

    [[nodiscard]] bool operator==(const TestMode&) const = default;
};

/**
 * @brief Configuration for normalizing raw UTF-8 text before word tokenization.
 */
struct TYPR_API NormalizerOptions {
    bool normalizeSmartQuotes = true; ///< Map curly quotes ('‘'/'’'/'“'/'”') to ASCII '\'' / '"'.
    bool normalizeDashes = true;      ///< Map en/em dashes ('–'/'—') to '-' and ellipsis ('…') to "...".
    bool stripControlChars = true;    ///< Drop ASCII control chars other than whitespace.

    [[nodiscard]] bool operator==(const NormalizerOptions&) const = default;
};

/**
 * @brief Modifiers applied to generated word streams.
 */
struct TYPR_API TextModifiers {
    bool punctuation = false; ///< Inject sentence capitalization and common punctuation marks.
    bool numbers = false;     ///< Inject realistic 1-4 digit numbers into the word stream.
    uint64_t seed = 0;        ///< Deterministic PRNG seed (0 = non-deterministic entropy).

    [[nodiscard]] bool operator==(const TextModifiers&) const = default;
};

/**
 * @brief Optional challenge rules that fail a session when breached.
 */
struct TYPR_API SessionRules {
    double minWpm = 0.0;      ///< Fail if net WPM drops below threshold after 3s grace period (0 = disabled).
    double minAccuracy = 0.0; ///< Fail if accuracy drops below threshold after 5 keystrokes (0 = disabled).
    bool suddenDeath = false; ///< Fail immediately on the first mistyped character (Master mode).

    [[nodiscard]] bool operator==(const SessionRules&) const = default;
};

/**
 * @brief Configuration parameters passed to @ref Engine::create().
 */
struct TYPR_API EngineConfig {
    TestMode testMode = TestMode::words(25);             ///< Orthogonal test mode (Time/Words/Quote/Zen).
    StopOnError stopOnError = StopOnError::Off;          ///< Error advancement policy.
    ConfidenceMode confidenceMode = ConfidenceMode::Off; ///< Backspace restriction policy.
    SessionRules rules{};                                ///< Optional challenge fail rules.
    TextModifiers modifiers{};                           ///< Punctuation / numbers generator flags.
    NormalizerOptions normalizer{};                    ///< Text normalization options.
    size_t maxExtraChars = 20;                         ///< Max overflow chars allowed per word.
    std::shared_ptr<IContentProvider> contentProvider; ///< Content source (required for Time/Words/Quote; optional for Zen).
    std::shared_ptr<IRepository> autoSaveRepo;         ///< Optional repository for auto-save.
    bool autoSaveEnabled = false;                      ///< Auto-persist sessions on completion/timeout/stop.
    LogSink logSink;                                   ///< Optional diagnostic log callback.
    std::shared_ptr<IClock> clock;                     ///< Optional monotonic clock (defaults to @ref SteadyClock).
};

/**
 * @brief Core word-based UTF-8 typing session engine.
 *
 * Manages session lifecycle (@ref EngineState::Idle -> @ref EngineState::Ready ->
 * @ref EngineState::Running -> @ref EngineState::Finished), word-level evaluation
 * (@c Correct / @c Incorrect / @c Extra / @c Missed), orthogonal modes & modifiers,
 * per-second WPM/error telemetry, per-key latency analytics, typed event dispatch,
 * and optional auto-save persistence.
 *
 * @note @ref Engine is single-threaded; callers must externally synchronize
 *       concurrent access to the same instance. Non-copyable, movable.
 */
class TYPR_API Engine {
public:
    /**
     * @brief Validate @p config and construct an @ref Engine instance.
     * @param config Engine configuration.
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
     * @brief Load initial words and transition to @ref EngineState::Ready.
     *
     * The session clock does not begin ticking until the first keystroke
     * transitions the engine to @ref EngineState::Running.
     *
     * @return Empty result on success, @ref ErrorCode::AlreadyRunning if active,
     *         or @ref ErrorCode::EmptyContent / @ref ErrorCode::ContentFailed on load error.
     */
    [[nodiscard]] Result<void> start();

    /**
     * @brief Explicitly stop an active (@c Ready, @c Running, or @c Paused) session.
     * @return Empty result on success (no-op if already @c Finished), or @ref ErrorCode::NotRunning.
     */
    [[nodiscard]] Result<void> stop();

    /**
     * @brief Pause a @c Running session, freezing the monotonic timer.
     * @return Empty result on success, or @ref ErrorCode::NotRunning.
     */
    [[nodiscard]] Result<void> pause();

    /**
     * @brief Resume a @c Paused session.
     * @return Empty result on success, or @ref ErrorCode::NotRunning if not paused.
     */
    [[nodiscard]] Result<void> resume();

    /**
     * @brief Reset the engine to @ref EngineState::Idle, clearing all session data.
     */
    void reset();

    /**
     * @brief Reset and immediately start a new session in one call.
     */
    [[nodiscard]] Result<void> restart();

    /**
     * @brief Advance the session timer, sample per-second telemetry, and trigger timeout if expired.
     */
    void tick();

    // ── Keystroke Input ──────────────────────────────────────────────────────

    /**
     * @brief Process a single Unicode codepoint keystroke (Space advances words).
     * @param codepoint Typed Unicode scalar value.
     */
    void keyPress(char32_t codepoint);

    /**
     * @brief Convenience overload for ASCII keystrokes.
     * @param ch Typed ASCII character.
     */
    void keyPress(char ch);

    /**
     * @brief Process the first UTF-8 codepoint from @p utf8Char.
     * @param utf8Char UTF-8 encoded character string.
     */
    void keyPressUtf8(std::string_view utf8Char);

    /**
     * @brief Delete the last typed codepoint (or return to the previous erroneous word if permitted).
     */
    void backspacePress();

    /**
     * @brief Delete the entire active word's typed input (equivalent to Ctrl+Backspace).
     */
    void backspaceWord();

    // ── State & Telemetry Queries ────────────────────────────────────────────

    /** @brief Current algebraic lifecycle state. */
    [[nodiscard]] EngineState state() const noexcept;

    /** @brief Reason the session ended (@ref FinishReason::None while active or idle). */
    [[nodiscard]] FinishReason finishReason() const noexcept;

    /** @brief Remaining time in @c Time mode (0ms for other modes or once expired). */
    [[nodiscard]] std::chrono::milliseconds remainingTime() const noexcept;

    /** @brief Compute up-to-date session statistics, timeline, and per-key analytics. */
    [[nodiscard]] SessionStats stats() const;

    /**
     * @brief Return a zero-copy @ref SnapshotView of the current session state.
     * @warning Invalidated by subsequent mutating calls on this @ref Engine.
     */
    [[nodiscard]] SnapshotView snapshotView() const;

    /** @brief Return a self-contained owned @ref Snapshot copy of the current session state. */
    [[nodiscard]] Snapshot snapshot() const;

    // ── Configuration ────────────────────────────────────────────────────────

    [[nodiscard]] const TestMode& testMode() const noexcept;
    /** @brief Update @ref TestMode (returns @ref ErrorCode::AlreadyRunning if active/paused). */
    [[nodiscard]] Result<void> setTestMode(TestMode mode) noexcept;

    [[nodiscard]] StopOnError stopOnError() const noexcept;
    void setStopOnError(StopOnError policy) noexcept;

    [[nodiscard]] ConfidenceMode confidenceMode() const noexcept;
    void setConfidenceMode(ConfidenceMode mode) noexcept;

    [[nodiscard]] const TextModifiers& modifiers() const noexcept;
    /** @brief Update @ref TextModifiers (returns @ref ErrorCode::AlreadyRunning if active/paused). */
    [[nodiscard]] Result<void> setModifiers(TextModifiers modifiers) noexcept;

    [[nodiscard]] const SessionRules& rules() const noexcept;
    void setRules(SessionRules rules) noexcept;

    /** @brief Replace content provider (returns @ref ErrorCode::AlreadyRunning if active/paused). */
    [[nodiscard]] Result<void> setContentProvider(std::shared_ptr<IContentProvider> provider);
    void setAutoSave(std::shared_ptr<IRepository> repo, bool enabled);
    void setLogSink(LogSink sink);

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
