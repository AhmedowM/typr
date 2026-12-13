/**
 * @file clock.hpp
 * @brief Injectable monotonic clock port for deterministic timing and testing.
 */
#pragma once

#include <typr/export.h>

#include <chrono>

namespace typr {

/**
 * @brief Abstract monotonic clock interface used by @ref Engine.
 *
 * Production code uses @c std::chrono::steady_clock internally by default;
 * unit tests can inject a deterministic fake clock via @ref EngineConfig::clock.
 */
class TYPR_API IClock {
public:
    using Duration = std::chrono::milliseconds; ///< Resolution used for session timing.
    using TimePoint = std::chrono::steady_clock::time_point;

    virtual ~IClock() = default;

    /**
     * @brief Return the current monotonic timestamp.
     * @return Monotonic time point (must never move backwards).
     */
    [[nodiscard]] virtual TimePoint now() const noexcept = 0;
};

} // namespace typr
