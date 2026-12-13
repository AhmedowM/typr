#include "SettingsBar.hpp"
#include "../BigText.hpp"
#include "../Theme.hpp"

#include <ftxui/dom/elements.hpp>
#include <string>

namespace typr::ui {

namespace {

[[nodiscard]] ftxui::Element buildCenterNav(int activeTab, bool compact) {
    using namespace ftxui;
    const auto& th = activeTheme();

    auto navItem = [&](const std::string& label, bool active) {
        return text(label) | color(active ? th.accent : th.sub) | (active ? bold : nothing);
    };

    const bool typeActive = (activeTab == 0 || activeTab == 1);
    if (compact) {
        return hbox(Elements{
            navItem("F1", typeActive),
            text("·") | color(th.sub),
            navItem("F2", activeTab == 2),
            text("·") | color(th.sub),
            navItem("F3", activeTab == 3),
            text("·") | color(th.sub),
            navItem("F4", activeTab == 4),
        });
    }

    return hbox(Elements{
        navItem("F1 type", typeActive),
        text(" · ") | color(th.sub),
        navItem("F2 history", activeTab == 2),
        text(" · ") | color(th.sub),
        navItem("F3 stats", activeTab == 3),
        text(" · ") | color(th.sub),
        navItem("F4 info", activeTab == 4),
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

    const bool isCompact = (tier == LayoutTier::Compact);

    // 3-column pinned top bar: Left (Logo) | Center (F1-F4 Nav) | Right (F5 Theme)
    Element leftSlot = isCompact
        ? (text("typr") | bold | color(th.accent))
        : BigText::render("typr", th.accent, true, false);

    Element centerSlot = buildCenterNav(st.activeTab, isCompact) | vcenter;

    Element rightSlot = (text("F5 " + std::string(th.name)) | color(th.sub)) | vcenter;

    auto topBar = hbox(Elements{
        std::move(leftSlot) | size(WIDTH, GREATER_THAN, isCompact ? 6 : 18),
        filler(),
        std::move(centerSlot),
        filler(),
        std::move(rightSlot) | align_right | size(WIDTH, GREATER_THAN, isCompact ? 10 : 18),
    });

    Element result;
    if (st.showConfigStrip) {
        auto pillBar = applyPanelBg(hbox(Elements{
            text(isCompact ? " " : "  "),
            buildConfigItems(st, isCompact),
            text(isCompact ? " " : "  "),
        })) | hcenter;

        if (tier == LayoutTier::Wide) {
            result = vbox(Elements{
                std::move(topBar),
                text(""),
                std::move(pillBar),
            });
        } else {
            result = vbox(Elements{
                std::move(topBar),
                std::move(pillBar),
            });
        }
    } else {
        result = std::move(topBar);
    }

    if (st.isTypingActive) {
        result |= dim;
    }

    if (!isCompact) {
        return vbox(Elements{
            text(""),
            text(""),
            std::move(result),
        });
    }
    return result;
}

} // namespace typr::ui
