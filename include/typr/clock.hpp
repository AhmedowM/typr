/**
 * @file clock.hpp
 * @brief Injectable monotonic clock port for deterministic timing and testing.
 */
#pragma once

#include <typr/export.h>

#include <chrono>
#include <memory>

namespace typr {

/**
 * @brief Abstract monotonic clock interface used by @ref Engine.
 *
 * Production code uses @ref SteadyClock; unit tests can inject a deterministic
 * fake clock so session timing and timeout tests run instantaneously.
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

/**
 * @brief Default monotonic clock backed by @c std::chrono::steady_clock.
 */
class TYPR_API SteadyClock final : public IClock {
public:
    [[nodiscard]] TimePoint now() const noexcept override {
        return std::chrono::steady_clock::now();
    }

    /**
     * @brief Obtain a shared instance of the default @ref SteadyClock.
     * @return Shared pointer to a process-lifetime @ref SteadyClock.
     */
    [[nodiscard]] static std::shared_ptr<IClock> instance();
};

} // namespace typr
