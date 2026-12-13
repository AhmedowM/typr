#include "ResultsScreen.hpp"
#include "../BigText.hpp"
#include "../Format.hpp"
#include "../Theme.hpp"
#include "../components/SettingsBar.hpp"
#include "../components/WpmGraph.hpp"
#include "../../engine/EngineBridge.hpp"
#include "../../storage/Storage.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace typr::ui {

namespace {

[[nodiscard]] std::string formatWeakestKeys(const std::vector<KeyStat>& keyStats) {
    std::vector<KeyStat> withMisses;
    for (const auto& ks : keyStats) {
        if (ks.misses > 0 && ks.codepoint >= 0x21 && ks.codepoint < 0x7F) {
            withMisses.push_back(ks);
        }
    }
    if (withMisses.empty()) {
        return "none (clean!)";
    }
    std::ranges::sort(withMisses, [](const KeyStat& a, const KeyStat& b) {
        if (a.accuracy() != b.accuracy()) return a.accuracy() < b.accuracy();
        return a.misses > b.misses;
    });

    std::string out;
    const size_t take = std::min<size_t>(3, withMisses.size());
    for (size_t i = 0; i < take; ++i) {
        if (i > 0) out += "  ";
        std::string glyph;
        utf8::appendCodepoint(withMisses[i].codepoint, glyph);
        out += glyph + "(" + std::to_string(static_cast<int>(withMisses[i].accuracy())) + "%)";
    }
    return out;
}

} // namespace

ftxui::Component ResultsScreen(
    EngineBridge& engine,
    Storage& storage,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    ResultsScreenCallbacks callbacks) {

    using namespace ftxui;
    using ftxui::Event;

    EngineBridge* enginePtr = &engine;
    Storage* storagePtr = &storage;
    auto onRestart = callbacks.onRestart;
    auto onNext = callbacks.onNext;
    auto onMain = callbacks.onMain;

    auto renderer = Renderer(std::function<Element(bool)>([enginePtr, storagePtr, hitBoxes](bool) {
        const auto& th = activeTheme();
        const LayoutTier tier = detectLayoutTier();
        const auto snap = enginePtr->engine().snapshotView();
        const auto& stats = snap.stats;
        const auto& tm = enginePtr->engine().testMode();
        const bool failed = (snap.finishReason == FinishReason::Failed);

        TopChromeState chrome{};
        chrome.activeTab = 1;
        chrome.testMode = tm;
        chrome.showConfigStrip = false;
        chrome.hitBoxes = hitBoxes.get();

        bool isPB = false;
        if (!failed && stats.wpm > 0.0) {
            if (auto bestRes = storagePtr->repo().getBestWpmByMode(tm.label()); bestRes && bestRes->has_value()) {
                isPB = stats.wpm >= (*bestRes)->wpm;
            } else {
                isPB = true;
            }
        }

        const std::string wpmStr = std::to_string(static_cast<int>(stats.wpm));
        const std::string accStr = std::to_string(static_cast<int>(stats.accuracy)) + "%";

        Element heroCol;
        if (tier == LayoutTier::Compact) {
            heroCol = hbox(Elements{
                text("wpm ") | color(th.sub),
                text(wpmStr) | bold | color(failed ? th.error : th.accent),
                text("   acc ") | color(th.sub),
                text(accStr) | bold | color(failed ? th.error : th.accent),
                failed ? (text("   ✗ FAILED") | bold | color(th.error))
                       : (isPB ? (text("   ★ PB") | bold | color(th.accent)) : emptyElement()),
            }) | center;
        } else {
            Elements heroItems;
            if (failed) {
                heroItems.push_back(text("✗ FAILED (challenge rule)") | bold | color(th.error));
            } else if (isPB) {
                heroItems.push_back(text("★ new personal best") | bold | color(th.accent));
            }
            heroItems.push_back(text("wpm") | color(th.sub));
            heroItems.push_back(BigText::render(wpmStr, failed ? th.error : th.accent, true, false));
            heroItems.push_back(text("acc") | color(th.sub));
            heroItems.push_back(BigText::render(accStr, failed ? th.error : th.accent, true, false));
            heroCol = vbox(std::move(heroItems)) | size(WIDTH, GREATER_THAN, 18);
        }

        std::vector<WpmGraphPoint> graphPts;
        graphPts.reserve(stats.timeline.size());
        for (const auto& s : stats.timeline) {
            graphPts.push_back(WpmGraphPoint{s.wpm, s.rawWpm, s.errors});
        }

        const int termW = Terminal::Size().dimx;
        const int graphCols = (tier == LayoutTier::Compact)
            ? std::clamp(termW - 10, 24, 60)
            : std::clamp(termW - 34, 30, 72);
        const int graphRows = (tier == LayoutTier::Compact) ? 5 : 8;

        auto graphElem = renderWpmGraph(graphPts, "wpm timeline", true, graphCols, graphRows) | flex;

        Element mainArea = (tier == LayoutTier::Compact)
            ? vbox(Elements{std::move(heroCol), text(""), std::move(graphElem)})
            : hbox(Elements{std::move(heroCol), text("   "), std::move(graphElem) | vcenter});

        auto metaCell = [&](const std::string& label, const std::string& val, Color valColor) {
            return vbox(Elements{
                text(label) | color(th.sub),
                text(val) | bold | color(valColor),
            }) | flex;
        };

        const std::string charsStr =
            std::to_string(stats.chars.correct) + "/" +
            std::to_string(stats.chars.incorrect) + "/" +
            std::to_string(stats.chars.extra) + "/" +
            std::to_string(stats.chars.missed);

        auto metaRow = hbox(Elements{
            metaCell("test type", tm.label(), th.text),
            metaCell("raw", std::to_string(static_cast<int>(stats.wpmRaw)), th.text),
            metaCell("characters", charsStr, th.text),
            metaCell("consistency", std::to_string(static_cast<int>(stats.consistency)) + "%", th.text),
            metaCell("time", formatDuration(stats.duration), th.text),
            metaCell("weakest keys", formatWeakestKeys(stats.keyStats), th.error),
        });

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                filler(),
                std::move(mainArea),
                text(""),
                separator() | color(th.panel),
                text(""),
                std::move(metaRow),
                filler(),
            }) | flex),
            footer({"Tab: restart", "Enter: next", "F2: history", "F3: stats", "F4: settings"}),
        }) | flex);
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([onRestart, onNext, onMain](Event event) {
        if (event == Event::Tab || event == Event::CtrlR) {
            if (onRestart) onRestart();
            return true;
        }
        if (event == Event::Return || event == Event::CtrlN) {
            if (onNext) onNext();
            return true;
        }
        if (event == Event::Escape) {
            if (onMain) onMain();
            return true;
        }
        return false;
    }));
}

} // namespace typr::ui
