/**
 * @file stats.hpp
 * @brief Typing session statistics, persisted session records, and pure WPM/accuracy math.
 */
#pragma once

#include <typr/export.h>

#include <chrono>
#include <cstdint>
#include <string>

namespace typr {

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Point-in-time metrics for an active or completed typing session.
 */
struct TYPR_API SessionStats {
    std::string timestamp;                     ///< UTC ISO-8601 timestamp ("YYYY-MM-DDTHH:MM:SS").
    std::chrono::milliseconds duration{0};     ///< Elapsed typing duration in milliseconds.
    uint32_t correctKeystrokes = 0;            ///< Number of matching keystrokes.
    uint32_t incorrectKeystrokes = 0;          ///< Number of mistyped keystrokes.
    uint32_t totalKeystrokes = 0;              ///< Total keystrokes (correct + incorrect).
    double accuracy = 100.0;                   ///< Accuracy percentage in [0, 100].
    double wpm = 0.0;                          ///< Accuracy-adjusted words per minute.
    double wpmRaw = 0.0;                       ///< Unadjusted words per minute (chars / 5 / min).

    [[nodiscard]] bool operator==(const SessionStats&) const = default;
};

/**
 * @brief Persisted session record stored in and retrieved from an @ref IRepository.
 */
struct TYPR_API SessionData {
    int64_t id = 0;            ///< Unique record ID (assigned by repository; 0 = unsaved).
    std::string timestamp;     ///< UTC ISO-8601 timestamp ("YYYY-MM-DDTHH:MM:SS").
    std::string mode;          ///< Typing mode label ("strict" or "flow").
    int64_t totalChars = 0;    ///< Total keystrokes recorded.
    int64_t correctChars = 0;  ///< Correctly typed keystrokes.
    int64_t durationMs = 0;    ///< Session duration in milliseconds.
    double wpm = 0.0;          ///< Accuracy-adjusted WPM.
    double wpmRaw = 0.0;       ///< Raw WPM.
    double accuracy = 100.0;   ///< Accuracy percentage in [0, 100].

    [[nodiscard]] bool operator==(const SessionData&) const = default;
};

TYPR_MSVC_WARNING_POP

/**
 * @brief Pure calculation of accuracy, raw WPM, and adjusted WPM.
 *
 * @param correctKeystrokes Number of correct keystrokes.
 * @param totalKeystrokes   Total keystrokes recorded.
 * @param completedChars    Number of characters completed (cursor progress across segments).
 * @param duration          Elapsed typing time.
 * @return Populated @ref SessionStats (with @ref SessionStats::timestamp left empty).
 */
[[nodiscard]] TYPR_API SessionStats computeSessionStats(
    uint32_t correctKeystrokes,
    uint32_t totalKeystrokes,
    uint64_t completedChars,
    std::chrono::milliseconds duration) noexcept;

} // namespace typr
