/**
 * @file stats_math.hpp
 * @brief Internal pure math helpers for session statistics and consistency.
 */
#pragma once

#include <typr/stats.hpp>

#include <chrono>
#include <span>

namespace typr::detail {

[[nodiscard]] double computeConsistency(std::span<const TimelineSample> timeline) noexcept;

[[nodiscard]] LiveMetrics computeLiveMetrics(
    const CharStats& chars,
    uint32_t correctKeystrokes,
    uint32_t totalKeystrokes,
    std::chrono::milliseconds duration,
    std::span<const TimelineSample> timeline = {}) noexcept;

} // namespace typr::detail
