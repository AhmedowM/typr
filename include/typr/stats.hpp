/**
 * @file stats.hpp
 * @brief Monkeytype/Keybr-grade typing telemetry, zero-allocation @ref LiveMetrics,
 *        full @ref SessionStats, and persisted @ref SessionData.
 */
#pragma once

#include <typr/export.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace typr {

TYPR_MSVC_WARNING_PUSH
TYPR_MSVC_DISABLE_DLL_WARN

/**
 * @brief Four-way Monkeytype character breakdown for a typing session.
 */
struct TYPR_API CharStats {
    uint32_t correct = 0;   ///< Characters in correctly typed words (plus separating spaces).
    uint32_t incorrect = 0; ///< Substituted wrong characters within target word length.
    uint32_t extra = 0;     ///< Overflow characters typed past a word's target length.
    uint32_t missed = 0;    ///< Unreached target characters skipped when advancing a word.

    /** @brief Total characters across all four categories. */
    [[nodiscard]] constexpr uint32_t total() const noexcept {
        return correct + incorrect + extra + missed;
    }

    [[nodiscard]] bool operator==(const CharStats&) const = default;
};

/**
 * @brief Zero-allocation scalar metrics for real-time frame rendering in @ref SnapshotView.
 */
struct TYPR_API LiveMetrics {
    std::chrono::milliseconds duration{0}; ///< Active elapsed typing duration in milliseconds.
    CharStats chars;                       ///< Four-way character breakdown.
    uint32_t correctKeystrokes = 0;        ///< Total matching keystrokes (including backspaced ones).
    uint32_t incorrectKeystrokes = 0;      ///< Total mistyped keystrokes.
    uint32_t totalKeystrokes = 0;          ///< Total keystrokes recorded (correct + incorrect).
    double accuracy = 100.0;               ///< Keystroke accuracy percentage in [0, 100].
    double wpm = 0.0;                      ///< Net WPM: (chars.correct / 5) / minutes.
    double wpmRaw = 0.0;                   ///< Raw WPM: ((chars.correct + chars.incorrect + chars.extra) / 5) / minutes.
    double consistency = 100.0;            ///< WPM consistency percentage in [0, 100].

    [[nodiscard]] bool operator==(const LiveMetrics&) const = default;
};

/**
 * @brief One-second telemetry sample for live and post-session WPM/error charts.
 */
struct TYPR_API TimelineSample {
    uint32_t second = 0;   ///< 1-based elapsed second index (1, 2, 3, ...).
    double wpm = 0.0;      ///< Cumulative net WPM at this second.
    double rawWpm = 0.0;   ///< Interval (burst) raw WPM during this second.
    uint32_t errors = 0;   ///< Incorrect keystrokes recorded during this second.

    [[nodiscard]] bool operator==(const TimelineSample&) const = default;
};

/**
 * @brief Per-codepoint accuracy and inter-keystroke latency telemetry (Keybr-style).
 */
struct TYPR_API KeyStat {
    char32_t codepoint = 0;      ///< Expected Unicode codepoint.
    uint32_t hits = 0;           ///< Number of times typed correctly.
    uint32_t misses = 0;         ///< Number of times mistyped.
    double totalLatencyMs = 0.0; ///< Cumulative inter-keystroke latency in milliseconds.

    /** @brief Return @ref codepoint encoded as a UTF-8 string. */
    [[nodiscard]] std::string utf8() const;

    /** @brief Total attempts for this codepoint. */
    [[nodiscard]] constexpr uint32_t total() const noexcept {
        return hits + misses;
    }

    /** @brief Mean inter-keystroke latency in milliseconds (0.0 if no hits/misses). */
    [[nodiscard]] constexpr double avgLatencyMs() const noexcept {
        const uint32_t n = total();
        return n > 0 ? (totalLatencyMs / static_cast<double>(n)) : 0.0;
    }

    /** @brief Accuracy percentage in [0, 100] (100.0 if no attempts). */
    [[nodiscard]] constexpr double accuracy() const noexcept {
        const uint32_t n = total();
        return n > 0 ? (static_cast<double>(hits) / static_cast<double>(n)) * 100.0 : 100.0;
    }

    [[nodiscard]] bool operator==(const KeyStat&) const = default;
};

/**
 * @brief Complete point-in-time metrics and telemetry for a typing session.
 */
struct TYPR_API SessionStats {
    std::string timestamp;                 ///< UTC ISO-8601 timestamp ("YYYY-MM-DDTHH:MM:SS").
    std::chrono::milliseconds duration{0}; ///< Active elapsed typing duration in milliseconds.
    CharStats chars;                       ///< Four-way character breakdown.
    uint32_t correctKeystrokes = 0;        ///< Total matching keystrokes (including backspaced ones).
    uint32_t incorrectKeystrokes = 0;      ///< Total mistyped keystrokes.
    uint32_t totalKeystrokes = 0;          ///< Total keystrokes recorded (correct + incorrect).
    double accuracy = 100.0;               ///< Keystroke accuracy percentage in [0, 100].
    double wpm = 0.0;                      ///< Net WPM: (chars.correct / 5) / minutes.
    double wpmRaw = 0.0;                   ///< Raw WPM: ((chars.correct + chars.incorrect + chars.extra) / 5) / minutes.
    double consistency = 100.0;            ///< WPM consistency percentage in [0, 100].
    std::vector<TimelineSample> timeline;  ///< Per-second WPM/raw/error samples.
    std::vector<KeyStat> keyStats;         ///< Per-codepoint hit/miss/latency stats sorted by codepoint.

    [[nodiscard]] bool operator==(const SessionStats&) const = default;
};

/**
 * @brief Persisted session record stored in and retrieved from an @ref IRepository.
 */
struct TYPR_API SessionData {
    int64_t id = 0;             ///< Unique record ID (assigned by repository; 0 = unsaved).
    std::string timestamp;      ///< UTC ISO-8601 timestamp ("YYYY-MM-DDTHH:MM:SS").
    std::string mode;           ///< Canonical mode label (e.g. "time:30", "words:25", "quote", "zen").
    int64_t correctChars = 0;   ///< Correctly typed characters.
    int64_t incorrectChars = 0; ///< Incorrectly typed characters.
    int64_t extraChars = 0;     ///< Extra overflow characters.
    int64_t missedChars = 0;    ///< Missed skipped characters.
    int64_t durationMs = 0;     ///< Session duration in milliseconds.
    double wpm = 0.0;           ///< Net WPM.
    double wpmRaw = 0.0;        ///< Raw WPM.
    double accuracy = 100.0;    ///< Accuracy percentage in [0, 100].
    double consistency = 100.0; ///< Consistency percentage in [0, 100].

    /** @brief Total characters (correct + incorrect + extra + missed). */
    [[nodiscard]] constexpr int64_t totalChars() const noexcept {
        return correctChars + incorrectChars + extraChars + missedChars;
    }

    [[nodiscard]] bool operator==(const SessionData&) const = default;
};

TYPR_MSVC_WARNING_POP

} // namespace typr
