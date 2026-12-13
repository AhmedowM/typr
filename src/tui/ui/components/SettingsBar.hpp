#pragma once

#include <typr.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>

namespace typr::ui {

struct TopChromeState {
    int activeTab = 0; // 0=Type, 1=Results, 2=History, 3=Stats, 4=Info
    TestMode testMode = TestMode::time(std::chrono::seconds{30});
    StopOnError stopOnError = StopOnError::Off;
    TextModifiers modifiers{};
    std::string contentLabel = "common";
    bool isTypingActive = false; // true while EngineState::Running -> dims chrome
    bool showConfigStrip = true; // true on Typing screen
};

/**
 * @brief Render the responsive top header + config bar adapting to Compact / Standard / Wide terminals.
 */
[[nodiscard]] ftxui::Element renderTopChrome(const TopChromeState& state);

} // namespace typr::ui
