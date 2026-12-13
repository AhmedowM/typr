/**
 * @file snapshot.hpp
 * @brief Zero-copy @ref SnapshotView and owned @ref Snapshot representations of engine state.
 */
#pragma once

#include <typr/event.hpp>
#include <typr/export.h>
#include <typr/stats.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace typr {

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Non-owning, zero-copy view of the current session state for UI rendering.
 *
 * Valid until the next mutating call on @ref Engine (@c keyPress, @c backspacePress,
 * @c start, @c reset, etc.). Use @ref Engine::snapshot() if you need an owned copy.
 */
struct TYPR_API SnapshotView {
    std::string_view text;                   ///< Full UTF-8 text of the active segment.
    std::span<const char32_t> codepoints;    ///< Decoded Unicode codepoints of @ref text.
    std::span<const uint8_t> incorrectFlags; ///< Per-codepoint error flags (1 = incorrect, 0 = ok).
    size_t cursorIndex = 0;                  ///< Current cursor position in codepoints.
    char32_t expectedChar = 0;               ///< Expected codepoint at @ref cursorIndex (0 if done).
    SessionStats stats;                      ///< Current session statistics.
    EngineState state = EngineState::Idle;   ///< Current operational state.
    StopCause stopCause = StopCause::None;   ///< Last stop cause.

    /** @brief Number of codepoints in the active segment. */
    [[nodiscard]] size_t length() const noexcept { return codepoints.size(); }

    /** @brief Return whether the codepoint at @p index was typed incorrectly. */
    [[nodiscard]] bool isIncorrectAt(size_t index) const noexcept {
        return index < incorrectFlags.size() && incorrectFlags[index] != 0;
    }

    /** @brief Return @c true if the engine is currently running. */
    [[nodiscard]] bool isRunning() const noexcept { return state == EngineState::Running; }
    /** @brief Return @c true if the engine is paused. */
    [[nodiscard]] bool isPaused() const noexcept { return state == EngineState::Paused; }
    /** @brief Return @c true if the engine is idle with no stop cause. */
    [[nodiscard]] bool isIdle() const noexcept { return state == EngineState::Idle && stopCause == StopCause::None; }
    /** @brief Return @c true if the engine is in an error state. */
    [[nodiscard]] bool isError() const noexcept { return state == EngineState::Error; }
    /** @brief Return @c true if the session finished all content. */
    [[nodiscard]] bool isCompleted() const noexcept { return state == EngineState::Idle && stopCause == StopCause::Finished; }
    /** @brief Return @c true if the session timed out. */
    [[nodiscard]] bool isTimedOut() const noexcept { return state == EngineState::Idle && stopCause == StopCause::Timeout; }
    /** @brief Return @c true if the session was stopped by the user. */
    [[nodiscard]] bool isStopped() const noexcept { return state == EngineState::Idle && stopCause == StopCause::User; }
};

/**
 * @brief Self-contained owned copy of the engine state.
 *
 * Safe to store, pass across threads, or retain across subsequent engine mutations.
 */
struct TYPR_API Snapshot {
    std::string text;                        ///< Full UTF-8 text of the active segment.
    std::vector<char32_t> codepoints;        ///< Decoded Unicode codepoints of @ref text.
    std::vector<uint8_t> incorrectFlags;     ///< Per-codepoint error flags (1 = incorrect, 0 = ok).
    size_t cursorIndex = 0;                  ///< Current cursor position in codepoints.
    char32_t expectedChar = 0;               ///< Expected codepoint at @ref cursorIndex (0 if done).
    SessionStats stats;                      ///< Current session statistics.
    EngineState state = EngineState::Idle;   ///< Current operational state.
    StopCause stopCause = StopCause::None;   ///< Last stop cause.

    /** @brief Number of codepoints in the active segment. */
    [[nodiscard]] size_t length() const noexcept { return codepoints.size(); }

    /** @brief Return whether the codepoint at @p index was typed incorrectly. */
    [[nodiscard]] bool isIncorrectAt(size_t index) const noexcept {
        return index < incorrectFlags.size() && incorrectFlags[index] != 0;
    }

    /** @brief Construct a zero-copy @ref SnapshotView referencing this @ref Snapshot. */
    [[nodiscard]] SnapshotView view() const noexcept {
        return SnapshotView{
            .text = text,
            .codepoints = codepoints,
            .incorrectFlags = incorrectFlags,
            .cursorIndex = cursorIndex,
            .expectedChar = expectedChar,
            .stats = stats,
            .state = state,
            .stopCause = stopCause,
        };
    }

    /** @brief Return @c true if the engine is currently running. */
    [[nodiscard]] bool isRunning() const noexcept { return state == EngineState::Running; }
    /** @brief Return @c true if the engine is paused. */
    [[nodiscard]] bool isPaused() const noexcept { return state == EngineState::Paused; }
    /** @brief Return @c true if the engine is idle with no stop cause. */
    [[nodiscard]] bool isIdle() const noexcept { return state == EngineState::Idle && stopCause == StopCause::None; }
    /** @brief Return @c true if the engine is in an error state. */
    [[nodiscard]] bool isError() const noexcept { return state == EngineState::Error; }
    /** @brief Return @c true if the session finished all content. */
    [[nodiscard]] bool isCompleted() const noexcept { return state == EngineState::Idle && stopCause == StopCause::Finished; }
    /** @brief Return @c true if the session timed out. */
    [[nodiscard]] bool isTimedOut() const noexcept { return state == EngineState::Idle && stopCause == StopCause::Timeout; }
    /** @brief Return @c true if the session was stopped by the user. */
    [[nodiscard]] bool isStopped() const noexcept { return state == EngineState::Idle && stopCause == StopCause::User; }
};

TYPR_MSVC_WARNING_POP

} // namespace typr
