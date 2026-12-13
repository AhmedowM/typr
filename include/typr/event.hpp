/**
 * @file event.hpp
 * @brief Algebraic engine lifecycle enums, typed @c std::variant events, and RAII @ref CallbackHandle.
 */
#pragma once

#include <typr/error.hpp>
#include <typr/export.h>
#include <typr/stats.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <variant>

namespace typr {

/**
 * @brief Operational lifecycle state of the typing @ref Engine.
 */
enum class EngineState {
    Idle = 0, ///< No active session loaded (initial state or after @ref Engine::reset()).
    Ready,    ///< Words loaded; waiting for the first keystroke to start the clock.
    Running,  ///< Actively accepting keystrokes and advancing the session timer.
    Paused,   ///< Timer frozen; keystrokes ignored until @ref Engine::resume().
    Finished, ///< Session ended; inspect @ref Engine::finishReason() for cause.
    Error     ///< Last load/start failed; call @ref Engine::reset() or @ref Engine::start().
};

/**
 * @brief Reason why a typing session transitioned to @ref EngineState::Finished (or @ref EngineState::Error).
 */
enum class FinishReason {
    None = 0,  ///< Session has not finished yet.
    Completed, ///< All target words/quote were typed to completion.
    TimedOut,  ///< Session duration reached the configured @c Time limit.
    Stopped,   ///< Ended explicitly via @ref Engine::stop().
    Failed,    ///< Ended because a @ref SessionRules threshold (minWpm/minAccuracy/suddenDeath) was breached.
    Error      ///< Aborted due to an unrecoverable error.
};

/**
 * @brief Convert an @ref EngineState to its canonical lowercase string.
 */
[[nodiscard]] constexpr std::string_view toString(EngineState state) noexcept {
    switch (state) {
        case EngineState::Idle:     return "idle";
        case EngineState::Ready:    return "ready";
        case EngineState::Running:  return "running";
        case EngineState::Paused:   return "paused";
        case EngineState::Finished: return "finished";
        case EngineState::Error:    return "error";
    }
    return "unknown";
}

/**
 * @brief Convert a @ref FinishReason to its canonical lowercase string.
 */
[[nodiscard]] constexpr std::string_view toString(FinishReason reason) noexcept {
    switch (reason) {
        case FinishReason::None:      return "none";
        case FinishReason::Completed: return "completed";
        case FinishReason::TimedOut:  return "timed_out";
        case FinishReason::Stopped:   return "stopped";
        case FinishReason::Failed:    return "failed";
        case FinishReason::Error:     return "error";
    }
    return "unknown";
}

/** @brief Fired when content is loaded and the engine enters @ref EngineState::Ready. */
struct ReadyEvent {};

/** @brief Fired when the first keystroke transitions the engine from @ref EngineState::Ready to @ref EngineState::Running. */
struct StartedEvent {};

/** @brief Fired when a running session is paused. */
struct PausedEvent {};

/** @brief Fired when a paused session resumes. */
struct ResumedEvent {};

/** @brief Fired when a session ends (completed, timed out, or explicitly stopped). */
struct FinishedEvent {
    FinishReason reason = FinishReason::None; ///< Why the session finished.
    SessionStats stats;                       ///< Final session statistics and telemetry.
};

/** @brief Fired on every processed non-space keystroke. */
struct KeystrokeEvent {
    char32_t typed = 0;    ///< Unicode codepoint entered by the user.
    char32_t expected = 0; ///< Expected codepoint at the cursor (0 for extra chars or Zen mode).
    size_t wordIndex = 0;  ///< Zero-based word index where the keystroke occurred.
    size_t charIndex = 0;  ///< Zero-based codepoint index within the word.
    bool correct = false;  ///< @c true if @ref typed matched @ref expected (always true in Zen mode).
    bool isExtra = false;  ///< @c true if typed past the target word's length.
};

/** @brief Fired when the user advances past a word (via Space or finishing the final word). */
struct WordCompletedEvent {
    size_t wordIndex = 0; ///< Zero-based index of the completed word.
    bool correct = false; ///< @c true if typed characters exactly matched the target word.
};

/** @brief Fired when backspace (or @c backspaceWord) erases one or more characters. */
struct BackspaceEvent {
    size_t wordIndex = 0;  ///< Active word index after erasing.
    size_t charIndex = 0;  ///< Active character index within the word after erasing.
    bool erasedWord = false; ///< @c true if triggered by @ref Engine::backspaceWord().
};

/** @brief Fired when an engine error occurs. */
struct ErrorEvent {
    Error error; ///< Structured error details.
};

/**
 * @brief Discriminated union of all events emitted by @ref Engine.
 */
using Event = std::variant<
    ReadyEvent,
    StartedEvent,
    PausedEvent,
    ResumedEvent,
    FinishedEvent,
    KeystrokeEvent,
    WordCompletedEvent,
    BackspaceEvent,
    ErrorEvent>;

/** @brief Callable type invoked when an @ref Event is emitted. */
using EventCallback = std::function<void(const Event&)>;

namespace detail {
struct EventBus;
}

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Move-only RAII subscription handle returned by @ref Engine::onEvent().
 *
 * Automatically unsubscribes on destruction. Guarded by a @c std::weak_ptr to
 * the engine's internal event bus, so destroying a @ref CallbackHandle **after**
 * its @ref Engine is always safe (becomes a no-op).
 */
class TYPR_API CallbackHandle {
public:
    CallbackHandle() = default;
    ~CallbackHandle();

    CallbackHandle(const CallbackHandle&) = delete;
    CallbackHandle& operator=(const CallbackHandle&) = delete;

    CallbackHandle(CallbackHandle&& other) noexcept;
    CallbackHandle& operator=(CallbackHandle&& other) noexcept;

    /** @brief Explicitly disconnect the listener before destruction. */
    void disconnect() noexcept;

    /** @brief Check whether this handle currently holds an active subscription. */
    [[nodiscard]] explicit operator bool() const noexcept;

private:
    friend class Engine;
    CallbackHandle(std::weak_ptr<detail::EventBus> bus, uint64_t id) noexcept;

    std::weak_ptr<detail::EventBus> m_bus;
    uint64_t m_id = 0;
};

TYPR_MSVC_WARNING_POP

} // namespace typr
