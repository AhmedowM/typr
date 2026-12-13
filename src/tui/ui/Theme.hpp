#pragma once

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>
#include <ftxui/screen/terminal.hpp>
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace typr::ui {

/**
 * @brief Responsive layout breakpoint derived from current terminal dimensions.
 */
enum class LayoutTier {
    Compact = 0, ///< < 80x24: hide BigText logo & BigText hero digits, ultra-slim 1-row header.
    Standard,    ///< >= 80x24: BigText logo beside compact inline mode/nav strip.
    Wide         ///< >= 110x30: BigText logo + nav row on top, dedicated centered Monkeytype pill bar below.
};

/**
 * @brief Curated color palette for the Zen/Monkeytype TUI.
 */
struct ThemePalette {
    std::string_view name;
    ftxui::Color bg;
    ftxui::Color panel;
    ftxui::Color accent;
    ftxui::Color text;
    ftxui::Color sub;
    ftxui::Color error;
    ftxui::Color extra;
    ftxui::Color caretBg;
    ftxui::Color caretFg;
    bool useCustomBg = true;
};

[[nodiscard]] const ThemePalette& activeTheme();
[[nodiscard]] size_t activeThemeIndex();
void cycleTheme();
void setThemeIndex(size_t index);

[[nodiscard]] LayoutTier detectLayoutTier();

inline ftxui::Element applyThemeBg(ftxui::Element e) {
    const auto& th = activeTheme();
    if (th.useCustomBg) {
        return e | ftxui::bgcolor(th.bg) | ftxui::color(th.text);
    }
    return e | ftxui::color(th.text);
}

inline ftxui::Element applyPanelBg(ftxui::Element e) {
    const auto& th = activeTheme();
    if (th.useCustomBg) {
        return e | ftxui::bgcolor(th.panel);
    }
    return e;
}

// Legacy color aliases kept for any shared utility widgets
inline const ftxui::Color BG_DARK       = ftxui::Color::RGB(0x12, 0x12, 0x12);
inline const ftxui::Color BG_CARD       = ftxui::Color::RGB(0x1e, 0x1e, 0x1e);
inline const ftxui::Color BORDER_MED    = ftxui::Color::RGB(0x33, 0x33, 0x33);
inline const ftxui::Color BORDER_LIGHT  = ftxui::Color::RGB(0x44, 0x44, 0x44);
inline const ftxui::Color TEXT_PRIMARY  = ftxui::Color::RGB(0xe0, 0xe0, 0xe0);
inline const ftxui::Color ACCENT_CYAN   = ftxui::Color::RGB(0x00, 0xd7, 0xff);
inline const ftxui::Color STAT_GREEN    = ftxui::Color::RGB(0x00, 0xff, 0x00);
inline const ftxui::Color PB_ORANGE     = ftxui::Color::RGB(0xff, 0xaa, 0x00);
inline const ftxui::Color DIM_GRAY_1    = ftxui::Color::RGB(0x55, 0x55, 0x55);
inline const ftxui::Color DIM_GRAY_2    = ftxui::Color::RGB(0x88, 0x88, 0x88);
inline const ftxui::Color ERROR_RED     = ftxui::Color::RGB(0xff, 0x00, 0x00);
inline const ftxui::Color SUCCESS_GREEN = ftxui::Color::RGB(0x00, 0xff, 0x00);
inline const ftxui::Color TIMEOUT_RED   = ftxui::Color::RGB(0xff, 0x00, 0x00);
inline const ftxui::Color FOOTER_TEXT   = ftxui::Color::RGB(0x55, 0x55, 0x55);

inline const ftxui::Color ColorLabel          = DIM_GRAY_1;
inline const ftxui::Color ColorLabelDim       = DIM_GRAY_2;
inline const ftxui::Color ColorBorder         = BORDER_MED;
inline const ftxui::Color ColorCardBackground = BG_CARD;
inline const ftxui::Color ColorStatValue      = STAT_GREEN;

constexpr int MAX_CONTENT_WIDTH = 104;

inline ftxui::Element contain(ftxui::Element e) {
    const int termW = ftxui::Terminal::Size().dimx;
    const int targetW = std::max(20, std::min(termW - 2, MAX_CONTENT_WIDTH));
    return e | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, targetW)
             | ftxui::hcenter
             | ftxui::flex;
}

ftxui::Element header();
ftxui::Element footer(const std::vector<std::string>& hints = {});

} // namespace typr::ui
