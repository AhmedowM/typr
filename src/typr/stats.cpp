#include <typr/stats.hpp>

#include <algorithm>
#include <cmath>

namespace typr {

double computeConsistency(std::span<const TimelineSample> timeline) noexcept {
    if (timeline.size() < 2) {
        return 100.0;
    }

    double sum = 0.0;
    for (const auto& sample : timeline) {
        sum += sample.rawWpm;
    }
    const double mean = sum / static_cast<double>(timeline.size());
    if (mean <= 0.0) {
        return 100.0;
    }

    double sqDiffSum = 0.0;
    for (const auto& sample : timeline) {
        const double diff = sample.rawWpm - mean;
        sqDiffSum += diff * diff;
    }
    const double stddev = std::sqrt(sqDiffSum / static_cast<double>(timeline.size()));
    const double cv = stddev / mean;
    return std::clamp(100.0 * (1.0 - cv), 0.0, 100.0);
}

SessionStats computeSessionStats(
    const CharStats& chars,
    uint32_t correctKeystrokes,
    uint32_t totalKeystrokes,
    std::chrono::milliseconds duration,
    std::span<const TimelineSample> timeline) {

    SessionStats out{};
    out.duration = std::max(duration, std::chrono::milliseconds{0});
    out.chars = chars;
    out.correctKeystrokes = correctKeystrokes;
    out.totalKeystrokes = totalKeystrokes;
    out.incorrectKeystrokes = (totalKeystrokes >= correctKeystrokes)
        ? (totalKeystrokes - correctKeystrokes)
        : 0u;

    if (totalKeystrokes > 0) {
        out.accuracy = (static_cast<double>(correctKeystrokes) /
                        static_cast<double>(totalKeystrokes)) * 100.0;
    } else {
        out.accuracy = 100.0;
    }

    const double minutes = static_cast<double>(out.duration.count()) / 60000.0;
    if (minutes > 0.0) {
        const uint64_t rawChars = static_cast<uint64_t>(chars.correct) +
                                  static_cast<uint64_t>(chars.incorrect) +
                                  static_cast<uint64_t>(chars.extra);
        out.wpm = (static_cast<double>(chars.correct) / 5.0) / minutes;
        out.wpmRaw = (static_cast<double>(rawChars) / 5.0) / minutes;
    }

    out.consistency = computeConsistency(timeline);
    return out;
}

} // namespace typr
