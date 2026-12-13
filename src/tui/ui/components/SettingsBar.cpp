#include "SettingsBar.hpp"
#include "../BigText.hpp"
#include "../Theme.hpp"

#include <ftxui/dom/elements.hpp>
#include <string>

namespace typr::ui {

namespace {

[[nodiscard]] ftxui::Element maybeReflect(ftxui::Element elem, ftxui::Box* box) {
    return box ? (std::move(elem) | ftxui::reflect(*box)) : std::move(elem);
}

[[nodiscard]] ftxui::Element buildCenterNav(int activeTab, bool compact, ChromeHitBoxes* hb) {
    using namespace ftxui;
    const auto& th = activeTheme();

    auto navItem = [&](const std::string& label, bool active, size_t idx) {
        Element e = text(label) | color(active ? th.accent : th.sub) | (active ? bold : nothing);
        return maybeReflect(std::move(e), hb ? &hb->navTabs[idx] : nullptr);
    };

    const bool typeActive = (activeTab == 0 || activeTab == 1);
    const std::string sep = compact ? "·" : " · ";

    return hbox(Elements{
        navItem(compact ? "F1" : "F1 type", typeActive, 0),
        text(sep) | color(th.sub),
        navItem(compact ? "F2" : "F2 history", activeTab == 2, 1),
        text(sep) | color(th.sub),
        navItem(compact ? "F3" : "F3 stats", activeTab == 3, 2),
        text(sep) | color(th.sub),
        navItem(compact ? "F4" : "F4 settings", activeTab == 4, 3),
        text(sep) | color(th.sub),
        navItem(compact ? "F5" : "F5 info", activeTab == 5, 4),
    });
}

[[nodiscard]] ftxui::Element buildConfigItems(const TopChromeState& st, bool compact) {
    using namespace ftxui;
    const auto& th = activeTheme();
    ChromeHitBoxes* hb = st.hitBoxes;

    auto pill = [&](const std::string& label, bool active, Box* box) {
        Element e = text(label) | color(active ? th.accent : th.sub) | (active ? bold : nothing);
        return maybeReflect(std::move(e), box);
    };

    Elements items;
    if (!compact) {
        items.push_back(pill("@ punct", st.modifiers.punctuation, hb ? &hb->punctBtn : nullptr));
        items.push_back(text("  "));
        items.push_back(pill("# num", st.modifiers.numbers, hb ? &hb->numBtn : nullptr));
        items.push_back(text(" │ ") | color(th.sub));
    }

    items.push_back(pill("time", st.testMode.kind == TestModeKind::Time, hb ? &hb->modeBtns[0] : nullptr));
    items.push_back(text(" "));
    items.push_back(pill("words", st.testMode.kind == TestModeKind::Words, hb ? &hb->modeBtns[1] : nullptr));
    items.push_back(text(" "));
    items.push_back(pill("quote", st.testMode.kind == TestModeKind::Quote, hb ? &hb->modeBtns[2] : nullptr));
    items.push_back(text(" "));
    items.push_back(pill("zen", st.testMode.kind == TestModeKind::Zen, hb ? &hb->modeBtns[3] : nullptr));

    if (st.testMode.kind == TestModeKind::Time) {
        items.push_back(text(" │ ") | color(th.sub));
        items.push_back(pill("15", st.testMode.duration.count() == 15, hb ? &hb->subBtns[0] : nullptr));
        items.push_back(text(" "));
        items.push_back(pill("30", st.testMode.duration.count() == 30, hb ? &hb->subBtns[1] : nullptr));
        items.push_back(text(" "));
        items.push_back(pill("60", st.testMode.duration.count() == 60, hb ? &hb->subBtns[2] : nullptr));
    } else if (st.testMode.kind == TestModeKind::Words) {
        items.push_back(text(" │ ") | color(th.sub));
        items.push_back(pill("10", st.testMode.wordCount == 10, hb ? &hb->subBtns[0] : nullptr));
        items.push_back(text(" "));
        items.push_back(pill("25", st.testMode.wordCount == 25, hb ? &hb->subBtns[1] : nullptr));
        items.push_back(text(" "));
        items.push_back(pill("50", st.testMode.wordCount == 50, hb ? &hb->subBtns[2] : nullptr));
    }

    if (!compact) {
        items.push_back(text(" │ ") | color(th.sub));
        const std::string pol = std::string(toString(st.stopOnError));
        items.push_back(pill("stop:" + pol, st.stopOnError != StopOnError::Off, hb ? &hb->policyBtn : nullptr));
        items.push_back(text(" │ ") | color(th.sub));
        items.push_back(maybeReflect(
            text("src:" + st.contentLabel) | color(th.sub),
            hb ? &hb->contentBtn : nullptr));
    }

    return hbox(std::move(items));
}

} // namespace

ftxui::Element renderTopChrome(const TopChromeState& st) {
    using namespace ftxui;
    const auto& th = activeTheme();
    const LayoutTier tier = detectLayoutTier();
    const bool isCompact = (tier == LayoutTier::Compact);

    // 3-column pinned top bar: Left (Logo) | Center (F1-F5 Nav) | Right (F6 Theme)
    Element leftSlot = isCompact
        ? (text("typr") | bold | color(th.accent))
        : BigText::render("typr", th.accent, true, false);

    Element centerSlot = buildCenterNav(st.activeTab, isCompact, st.hitBoxes) | vcenter;

    Element rightSlot = maybeReflect(
        text("F6 " + std::string(th.name)) | color(th.sub),
        st.hitBoxes ? &st.hitBoxes->themeBtn : nullptr) | vcenter;

    auto topBar = hbox(Elements{
        std::move(leftSlot) | size(WIDTH, GREATER_THAN, isCompact ? 6 : 16),
        filler(),
        std::move(centerSlot),
        filler(),
        std::move(rightSlot) | align_right | size(WIDTH, GREATER_THAN, isCompact ? 10 : 16),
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
