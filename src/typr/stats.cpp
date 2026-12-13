#include <typr/stats.hpp>

#include <algorithm>

namespace typr {

SessionStats computeSessionStats(
    uint32_t correctKeystrokes,
    uint32_t totalKeystrokes,
    uint64_t completedChars,
    std::chrono::milliseconds duration) noexcept {

    SessionStats out{};
    out.duration = std::max(duration, std::chrono::milliseconds{0});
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
        out.wpmRaw = (static_cast<double>(completedChars) / 5.0) / minutes;
        out.wpm = out.wpmRaw * (out.accuracy / 100.0);
    }

    return out;
}

} // namespace typr
