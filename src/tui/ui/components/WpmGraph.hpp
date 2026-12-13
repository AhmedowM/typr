#pragma once

#include <ftxui/dom/elements.hpp>
#include <span>
#include <string>
#include <vector>

namespace typr::ui {

/**
 * @brief Data point for the shared Braille WPM line graph (Results timeline & Stats trend).
 */
struct WpmGraphPoint {
    double wpm = 0.0;
    double rawWpm = 0.0;
    uint32_t errors = 0;
};

/**
 * @brief Render a high-resolution FTXUI Braille Canvas line graph plotting
 *        net WPM (accent), raw WPM (muted), and error markers (error color).
 *
 * @param points     Ordered series (left-to-right).
 * @param title      Header label (e.g. "wpm timeline" or "session trend").
 * @param showErrors Whether to draw red error markers above points with errors > 0.
 * @param widthCols  Target terminal column width for the canvas (each col = 2 Braille dots).
 * @param heightRows Target terminal row height for the canvas (each row = 4 Braille dots).
 */
[[nodiscard]] ftxui::Element renderWpmGraph(
    std::span<const WpmGraphPoint> points,
    const std::string& title,
    bool showErrors = true,
    int widthCols = 52,
    int heightRows = 7);

} // namespace typr::ui
