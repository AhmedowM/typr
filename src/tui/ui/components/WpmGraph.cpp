#include "WpmGraph.hpp"
#include "../Theme.hpp"

#include <ftxui/dom/canvas.hpp>
#include <algorithm>
#include <cmath>
#include <string>

namespace typr::ui {

ftxui::Element renderWpmGraph(
    std::span<const WpmGraphPoint> points,
    const std::string& title,
    bool showErrors,
    int widthCols,
    int heightRows) {

    using namespace ftxui;
    const auto& th = activeTheme();

    const int safeCols = std::clamp(widthCols, 24, 90);
    const int safeRows = std::clamp(heightRows, 4, 12);

    if (points.size() < 2) {
        return applyPanelBg(vbox(Elements{
            text(title) | color(th.sub),
            filler(),
            text("not enough data yet — complete a session to plot") | color(th.sub) | center,
            filler(),
        }) | size(HEIGHT, EQUAL, safeRows + 2) | flex);
    }

    double minVal = 1e9;
    double maxVal = 0.0;
    for (const auto& p : points) {
        minVal = std::min({minVal, p.wpm, p.rawWpm});
        maxVal = std::max({maxVal, p.wpm, p.rawWpm});
    }
    minVal = std::max(0.0, std::floor(minVal / 10.0) * 10.0);
    maxVal = std::max(minVal + 20.0, std::ceil(maxVal / 10.0) * 10.0);

    const int cw = safeCols * 2;
    const int ch = safeRows * 4;
    Canvas c(cw, ch);

    auto mapX = [&](size_t i) -> int {
        if (points.size() <= 1) return 2;
        const double ratio = static_cast<double>(i) / static_cast<double>(points.size() - 1);
        return 2 + static_cast<int>(std::round(ratio * static_cast<double>(cw - 5)));
    };
    auto mapY = [&](double val) -> int {
        const double ratio = std::clamp((val - minVal) / (maxVal - minVal), 0.0, 1.0);
        return (ch - 3) - static_cast<int>(std::round(ratio * static_cast<double>(ch - 6)));
    };

    // Subtle horizontal mid-line
    const int midY = ch / 2;
    for (int x = 2; x < cw - 2; x += 6) {
        c.DrawPoint(x, midY, true, th.sub);
    }

    // Raw WPM (secondary muted line)
    for (size_t i = 1; i < points.size(); ++i) {
        c.DrawPointLine(mapX(i - 1), mapY(points[i - 1].rawWpm),
                        mapX(i), mapY(points[i].rawWpm), th.sub);
    }

    // Net WPM (primary accent line)
    for (size_t i = 1; i < points.size(); ++i) {
        c.DrawPointLine(mapX(i - 1), mapY(points[i - 1].wpm),
                        mapX(i), mapY(points[i].wpm), th.accent);
    }

    // Error markers (x)
    if (showErrors) {
        for (size_t i = 0; i < points.size(); ++i) {
            if (points[i].errors > 0) {
                const int ex = mapX(i);
                const int ey = std::max(2, mapY(points[i].wpm) - 2);
                c.DrawText(ex, ey, "x", th.error);
            }
        }
    }

    Elements legend;
    legend.push_back(text(title) | color(th.sub));
    legend.push_back(filler());
    legend.push_back(text("━ net ") | color(th.accent));
    legend.push_back(text("┄ raw ") | color(th.sub));
    if (showErrors) {
        legend.push_back(text("× err") | color(th.error));
    }

    auto yAxis = vbox(Elements{
        text(std::to_string(static_cast<int>(maxVal))) | color(th.sub) | align_right,
        filler(),
        text(std::to_string(static_cast<int>((minVal + maxVal) * 0.5))) | color(th.sub) | align_right,
        filler(),
        text(std::to_string(static_cast<int>(minVal))) | color(th.sub) | align_right,
    }) | size(WIDTH, EQUAL, 4);

    return applyPanelBg(vbox(Elements{
        hbox(std::move(legend)),
        hbox(Elements{
            yAxis,
            text(" "),
            canvas(std::move(c)) | flex,
        }) | flex,
    }) | size(HEIGHT, EQUAL, safeRows + 2));
}

} // namespace typr::ui
