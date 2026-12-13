#include "SettingsBar.hpp"
#include "../BigText.hpp"
#include "../Theme.hpp"

#include <ftxui/dom/elements.hpp>
#include <string>

namespace typr::ui {

namespace {

[[nodiscard]] ftxui::Element buildNavRow(int activeTab) {
    using namespace ftxui;
    const auto& th = activeTheme();

    auto navItem = [&](const std::string& label, bool active) {
        return text(label) | color(active ? th.accent : th.sub) | (active ? bold : nothing);
    };

    const bool typeActive = (activeTab == 0 || activeTab == 1);
    return hbox(Elements{
        navItem("F1 type", typeActive),
        text(" · ") | color(th.sub),
        navItem("F2 history", activeTab == 2),
        text(" · ") | color(th.sub),
        navItem("F3 stats", activeTab == 3),
        text(" · ") | color(th.sub),
        navItem("F4 info", activeTab == 4),
        text("  │  ") | color(th.sub),
        text("F5 " + std::string(th.name)) | color(th.sub),
    });
}

[[nodiscard]] ftxui::Element buildConfigItems(const TopChromeState& st, bool compact) {
    using namespace ftxui;
    const auto& th = activeTheme();

    auto pill = [&](const std::string& label, bool active) {
        return text(label) | color(active ? th.accent : th.sub) | (active ? bold : nothing);
    };

    Elements items;
    if (!compact) {
        items.push_back(pill("@ punct", st.modifiers.punctuation));
        items.push_back(text("  "));
        items.push_back(pill("# num", st.modifiers.numbers));
        items.push_back(text(" │ ") | color(th.sub));
    }

    items.push_back(pill("time", st.testMode.kind == TestModeKind::Time));
    items.push_back(text(" "));
    items.push_back(pill("words", st.testMode.kind == TestModeKind::Words));
    items.push_back(text(" "));
    items.push_back(pill("quote", st.testMode.kind == TestModeKind::Quote));
    items.push_back(text(" "));
    items.push_back(pill("zen", st.testMode.kind == TestModeKind::Zen));

    if (st.testMode.kind == TestModeKind::Time) {
        items.push_back(text(" │ ") | color(th.sub));
        items.push_back(pill("15", st.testMode.duration.count() == 15));
        items.push_back(text(" "));
        items.push_back(pill("30", st.testMode.duration.count() == 30));
        items.push_back(text(" "));
        items.push_back(pill("60", st.testMode.duration.count() == 60));
    } else if (st.testMode.kind == TestModeKind::Words) {
        items.push_back(text(" │ ") | color(th.sub));
        items.push_back(pill("10", st.testMode.wordCount == 10));
        items.push_back(text(" "));
        items.push_back(pill("25", st.testMode.wordCount == 25));
        items.push_back(text(" "));
        items.push_back(pill("50", st.testMode.wordCount == 50));
    }

    if (!compact) {
        items.push_back(text(" │ ") | color(th.sub));
        const std::string pol = std::string(toString(st.stopOnError));
        items.push_back(pill("stop:" + pol, st.stopOnError != StopOnError::Off));
        items.push_back(text(" │ ") | color(th.sub));
        items.push_back(text("F6 " + st.contentLabel) | color(th.sub));
    }

    return hbox(std::move(items));
}

} // namespace

ftxui::Element renderTopChrome(const TopChromeState& st) {
    using namespace ftxui;
    const auto& th = activeTheme();
    const LayoutTier tier = detectLayoutTier();

    Element result;

    if (tier == LayoutTier::Compact) {
        // Ultra-slim 1-row header (< 80x24): no BigText logo
        Elements row;
        row.push_back(text("typr") | bold | color(th.accent));
        if (st.showConfigStrip) {
            row.push_back(text(" │ ") | color(th.sub));
            row.push_back(buildConfigItems(st, true));
        }
        row.push_back(filler());
        row.push_back(text("F1-F4  F5:" + std::string(th.name)) | color(th.sub));
        result = hbox(std::move(row));
    } else if (tier == LayoutTier::Standard) {
        // BigText logo alongside compact inline nav + config strip
        auto logo = BigText::render("typr", th.accent, true, false);
        Elements rightLines;
        rightLines.push_back(buildNavRow(st.activeTab) | align_right);
        if (st.showConfigStrip) {
            rightLines.push_back(text(""));
            rightLines.push_back(
                applyPanelBg(hbox(Elements{text(" "), buildConfigItems(st, false), text(" ")}))
                | align_right);
        }
        result = hbox(Elements{
            std::move(logo),
            filler(),
            vbox(std::move(rightLines)) | vcenter,
        });
    } else {
        // Wide (>= 110x30): BigText logo + nav on top, dedicated centered Monkeytype pill bar below
        auto topRow = hbox(Elements{
            BigText::render("typr", th.accent, true, false),
            filler(),
            buildNavRow(st.activeTab) | vcenter,
        });

        if (st.showConfigStrip) {
            auto pillBar = applyPanelBg(hbox(Elements{
                text("  "),
                buildConfigItems(st, false),
                text("  "),
            })) | center;
            result = vbox(Elements{
                std::move(topRow),
                text(""),
                std::move(pillBar),
            });
        } else {
            result = std::move(topRow);
        }
    }

    if (st.isTypingActive) {
        result |= dim;
    }
    return result;
}

} // namespace typr::ui
