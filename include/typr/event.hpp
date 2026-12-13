/**
 * @file event.hpp
 * @brief Typed engine events (@c std::variant) and weak-pointer-guarded RAII @ref CallbackHandle.
 */
#pragma once

#include <typr/error.hpp>
#include <typr/export.h>
#include <typr/stats.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <variant>

namespace typr {

/**
 * @brief Operational state of the typing @ref Engine.
 */
enum class EngineState {
    Idle = 0, ///< Not running (before start, after reset, or after stop/finish/timeout).
    Running,  ///< Actively accepting keystrokes and advancing the session timer.
    Paused,   ///< Timer frozen; keystrokes ignored until @ref Engine::resume().
    Error     ///< Last start/load failed; call @ref Engine::reset() or @ref Engine::start().
};

/**
 * @brief Reason why a typing session ended.
 */
enum class StopCause {
    None = 0, ///< No stop reason (freshly idle or currently running).
    Timeout,  ///< Session duration reached the configured timeout.
    Finished, ///< All content was typed to completion.
    User,     ///< Stopped explicitly via @ref Engine::stop().
    Error     ///< Aborted due to an error.
};

/** @brief Fired when a typing session transitions to @ref EngineState::Running. */
struct StartedEvent {};

/** @brief Fired when a session ends (user stop, completion, or timeout). */
struct StoppedEvent {
    StopCause cause = StopCause::None; ///< Why the session stopped.
    SessionStats stats;                ///< Final session metrics.
};

/** @brief Fired when a running session is paused. */
struct PausedEvent {};

/** @brief Fired when a paused session resumes. */
struct ResumedEvent {};

/** @brief Fired when a session terminates due to reaching its timeout. */
struct TimeoutEvent {
    SessionStats stats; ///< Final metrics at timeout.
};

/** @brief Fired when all text in the session has been typed. */
struct FinishedEvent {
    SessionStats stats; ///< Final metrics at completion.
};

/** @brief Fired on every processed keystroke while running. */
struct KeystrokeEvent {
    char32_t typed = 0;    ///< Unicode codepoint entered by the user.
    char32_t expected = 0; ///< Expected Unicode codepoint at the cursor.
    size_t index = 0;      ///< Codepoint cursor index where the keystroke occurred.
    bool correct = false;  ///< @c true if @ref typed matched @ref expected.
};

/** @brief Fired when backspace moves the cursor backwards (Flow mode). */
struct BackspaceEvent {
    size_t newIndex = 0;        ///< Cursor index after moving back.
    bool erasedError = false;   ///< @c true if the erased position was previously marked incorrect.
};

/** @brief Fired when the current text segment reaches its end. */
struct SegmentCompletedEvent {
    size_t segmentIndex = 0; ///< Zero-based index of the completed segment.
};

/** @brief Fired when an engine error occurs. */
struct ErrorEvent {
    Error error; ///< Structured error details.
};

/**
 * @brief Discriminated union of all events emitted by @ref Engine.
 */
using Event = std::variant<
    StartedEvent,
    StoppedEvent,
    PausedEvent,
    ResumedEvent,
    TimeoutEvent,
    FinishedEvent,
    KeystrokeEvent,
    BackspaceEvent,
    SegmentCompletedEvent,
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
