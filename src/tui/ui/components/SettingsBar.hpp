#pragma once

#include <typr.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/box.hpp>
#include <array>
#include <string>

namespace typr::ui {

/**
 * @brief Hit-test boxes populated via ftxui::reflect() during renderTopChrome()
 *        so top nav tabs, theme button, and typing config pills are mouse-clickable.
 */
struct ChromeHitBoxes {
    std::array<ftxui::Box, 5> navTabs{};  // 0=Type, 1=History, 2=Stats, 3=Settings, 4=Info
    ftxui::Box themeBtn{};
    ftxui::Box punctBtn{};
    ftxui::Box numBtn{};
    std::array<ftxui::Box, 4> modeBtns{}; // 0=time, 1=words, 2=quote, 3=zen
    std::array<ftxui::Box, 3> subBtns{};  // 15/30/60 or 10/25/50
    ftxui::Box policyBtn{};
    ftxui::Box contentBtn{};
};

struct TopChromeState {
    int activeTab = 0; // 0=Type, 1=Results, 2=History, 3=Stats, 4=Settings, 5=Info
    TestMode testMode = TestMode::time(std::chrono::seconds{30});
    StopOnError stopOnError = StopOnError::Off;
    TextModifiers modifiers{};
    std::string contentLabel = "common";
    bool isTypingActive = false; // true while EngineState::Running & dimChrome -> dims chrome
    bool showConfigStrip = true; // true on Typing screen
    ChromeHitBoxes* hitBoxes = nullptr;
};

/**
 * @brief Render the responsive pinned 3-column header + optional typing config pill bar.
 */
[[nodiscard]] ftxui::Element renderTopChrome(const TopChromeState& state);

} // namespace typr::ui
