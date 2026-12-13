#include "Theme.hpp"

#include <array>
#include <atomic>

namespace typr::ui {

namespace {

const std::array<ThemePalette, 5>& palettes() {
    static const std::array<ThemePalette, 5> kPalettes = {{
        ThemePalette{
            "serika dark",
            ftxui::Color::RGB(0x32, 0x34, 0x37),
            ftxui::Color::RGB(0x2c, 0x2e, 0x31),
            ftxui::Color::RGB(0xe2, 0xb7, 0x14),
            ftxui::Color::RGB(0xd1, 0xd0, 0xc5),
            ftxui::Color::RGB(0x64, 0x66, 0x69),
            ftxui::Color::RGB(0xca, 0x47, 0x54),
            ftxui::Color::RGB(0x7e, 0x2a, 0x33),
            ftxui::Color::RGB(0xe2, 0xb7, 0x14),
            ftxui::Color::RGB(0x32, 0x34, 0x37),
            true,
        },
        ThemePalette{
            "catppuccin",
            ftxui::Color::RGB(0x1e, 0x1e, 0x2e),
            ftxui::Color::RGB(0x18, 0x18, 0x25),
            ftxui::Color::RGB(0xcb, 0xa6, 0xf7),
            ftxui::Color::RGB(0xcd, 0xd6, 0xf4),
            ftxui::Color::RGB(0x6c, 0x70, 0x86),
            ftxui::Color::RGB(0xf3, 0x8b, 0xa8),
            ftxui::Color::RGB(0xeb, 0xa0, 0xac),
            ftxui::Color::RGB(0xf5, 0xe0, 0xdc),
            ftxui::Color::RGB(0x1e, 0x1e, 0x2e),
            true,
        },
        ThemePalette{
            "nord",
            ftxui::Color::RGB(0x2e, 0x34, 0x40),
            ftxui::Color::RGB(0x27, 0x2c, 0x36),
            ftxui::Color::RGB(0x88, 0xc0, 0xd0),
            ftxui::Color::RGB(0xec, 0xef, 0xf4),
            ftxui::Color::RGB(0x61, 0x6e, 0x88),
            ftxui::Color::RGB(0xbf, 0x61, 0x6a),
            ftxui::Color::RGB(0xd0, 0x87, 0x70),
            ftxui::Color::RGB(0x88, 0xc0, 0xd0),
            ftxui::Color::RGB(0x2e, 0x34, 0x40),
            true,
        },
        ThemePalette{
            "gruvbox",
            ftxui::Color::RGB(0x28, 0x28, 0x28),
            ftxui::Color::RGB(0x1d, 0x20, 0x21),
            ftxui::Color::RGB(0xfa, 0xbd, 0x2f),
            ftxui::Color::RGB(0xeb, 0xdb, 0xb2),
            ftxui::Color::RGB(0x7c, 0x6f, 0x64),
            ftxui::Color::RGB(0xfb, 0x49, 0x34),
            ftxui::Color::RGB(0xcc, 0x24, 0x1d),
            ftxui::Color::RGB(0xfe, 0x80, 0x19),
            ftxui::Color::RGB(0x28, 0x28, 0x28),
            true,
        },
        ThemePalette{
            "native",
            ftxui::Color::Default,
            ftxui::Color::Default,
            ftxui::Color::Cyan,
            ftxui::Color::Default,
            ftxui::Color::GrayDark,
            ftxui::Color::Red,
            ftxui::Color::RedLight,
            ftxui::Color::White,
            ftxui::Color::Black,
            false,
        },
    }};
    return kPalettes;
}

std::atomic<size_t> g_themeIdx{0};

} // namespace

const ThemePalette& activeTheme() {
    const auto& p = palettes();
    return p[g_themeIdx.load(std::memory_order_relaxed) % p.size()];
}

size_t activeThemeIndex() {
    return g_themeIdx.load(std::memory_order_relaxed);
}

void cycleTheme() {
    const size_t n = palettes().size();
    const size_t cur = g_themeIdx.load(std::memory_order_relaxed);
    g_themeIdx.store((cur + 1) % n, std::memory_order_relaxed);
}

void setThemeIndex(size_t index) {
    g_themeIdx.store(index % palettes().size(), std::memory_order_relaxed);
}

LayoutTier detectLayoutTier() {
    const auto sz = ftxui::Terminal::Size();
    if (sz.dimx < 80 || sz.dimy < 24) {
        return LayoutTier::Compact;
    }
    if (sz.dimx >= 110 && sz.dimy >= 30) {
        return LayoutTier::Wide;
    }
    return LayoutTier::Standard;
}

ftxui::Element header() {
    const auto& th = activeTheme();
    return ftxui::text("typr") | ftxui::bold | ftxui::color(th.accent) | ftxui::center;
}

ftxui::Element footer(const std::vector<std::string>& hints) {
    const auto& th = activeTheme();
    ftxui::Elements items;
    for (size_t i = 0; i < hints.size(); ++i) {
        if (i > 0) {
            items.push_back(ftxui::text("   ") | ftxui::color(th.sub));
        }
        items.push_back(ftxui::text(hints[i]) | ftxui::color(th.sub));
    }
    auto row = ftxui::hbox(std::move(items)) | ftxui::center;
    if (detectLayoutTier() != LayoutTier::Compact) {
        return ftxui::vbox({std::move(row), ftxui::text("")});
    }
    return row;
}

} // namespace typr::ui
