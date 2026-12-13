#include "StatsScreen.hpp"
#include "../Theme.hpp"
#include "../components/SettingsBar.hpp"
#include "../components/WpmGraph.hpp"
#include "../../storage/Storage.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>
#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace typr::ui {

namespace {

[[nodiscard]] ftxui::Element renderQwertyHeatmap(
    const std::vector<KeyStat>& keyStats,
    const ThemePalette& th) {

    using namespace ftxui;

    std::unordered_map<char32_t, KeyStat> lookup;
    for (const auto& ks : keyStats) {
        const char32_t lower = (ks.codepoint >= U'A' && ks.codepoint <= U'Z') ? (ks.codepoint + 32) : ks.codepoint;
        auto& dst = lookup[lower];
        dst.codepoint = lower;
        dst.hits += ks.hits;
        dst.misses += ks.misses;
        dst.totalLatencyMs += ks.totalLatencyMs;
    }

    static constexpr std::array<const char*, 3> kRows = {
        "qwertyuiop",
        "asdfghjkl",
        "zxcvbnm",
    };

    // Find top 3 weakest keys
    std::vector<KeyStat> ranked;
    for (const auto& [cp, ks] : lookup) {
        if (cp >= U'a' && cp <= U'z' && ks.total() >= 3) {
            ranked.push_back(ks);
        }
    }
    std::ranges::sort(ranked, [](const KeyStat& a, const KeyStat& b) {
        if (a.accuracy() != b.accuracy()) return a.accuracy() < b.accuracy();
        return a.avgLatencyMs() > b.avgLatencyMs();
    });

    std::string weakSummary = ranked.empty() ? "type more to populate heatmap" : "weakest: ";
    const size_t take = std::min<size_t>(3, ranked.size());
    for (size_t i = 0; i < take; ++i) {
        if (i > 0) weakSummary += "  ";
        weakSummary.push_back(static_cast<char>(ranked[i].codepoint));
        weakSummary += "(" + std::to_string(static_cast<int>(ranked[i].accuracy())) + "% · " +
                       std::to_string(static_cast<int>(ranked[i].avgLatencyMs())) + "ms)";
    }

    Elements rowElems;
    for (size_t ri = 0; ri < kRows.size(); ++ri) {
        Elements keys;
        if (ri > 0) {
            keys.push_back(text(std::string(ri * 2, ' ')));
        }
        const std::string_view rowStr(kRows[ri]);
        for (size_t ki = 0; ki < rowStr.size(); ++ki) {
            if (ki > 0) keys.push_back(text(" "));
            const char ch = rowStr[ki];
            const char upper = static_cast<char>(ch - ('a' - 'A'));
            const auto it = lookup.find(static_cast<char32_t>(ch));

            Color col = th.sub;
            bool boldKey = false;
            if (it != lookup.end() && it->second.total() > 0) {
                const double acc = it->second.accuracy();
                if (acc >= 96.0) {
                    col = th.text;
                } else if (acc >= 90.0) {
                    col = th.accent;
                    boldKey = true;
                } else {
                    col = th.error;
                    boldKey = true;
                }
            }
            Element cap = text(std::string(" ") + upper + " ") | color(col) | (boldKey ? bold : nothing);
            if (th.useCustomBg) {
                cap |= bgcolor(th.bg);
            }
            keys.push_back(std::move(cap));
        }
        rowElems.push_back(hbox(std::move(keys)) | hcenter);
    }

    return applyPanelBg(vbox(Elements{
        hbox(Elements{
            text(" lifetime keyboard heatmap") | color(th.sub),
            filler(),
            text(weakSummary + " ") | color(ranked.empty() ? th.sub : th.error),
        }),
        vbox(std::move(rowElems)),
    }));
}

} // namespace

ftxui::Component StatsScreen(
    Storage& storage,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    StatsScreenCallbacks callbacks) {

    using namespace ftxui;
    using ftxui::Event;

    auto renderer = Renderer(std::function<Element(bool)>([&storage, hitBoxes](bool) {
        const auto& th = activeTheme();
        const LayoutTier tier = detectLayoutTier();

        TopChromeState chrome{};
        chrome.activeTab = 3;
        chrome.showConfigStrip = false;
        chrome.hitBoxes = hitBoxes.get();

        // Personal Bests Matrix across core presets
        static constexpr std::array<std::pair<const char*, const char*>, 6> kPbModes = {{
            {"15s", "time:15"},
            {"30s", "time:30"},
            {"60s", "time:60"},
            {"10w", "words:10"},
            {"25w", "words:25"},
            {"50w", "words:50"},
        }};

        Elements pbCards;
        for (size_t i = 0; i < kPbModes.size(); ++i) {
            if (i > 0) pbCards.push_back(text(" "));
            auto pbRes = storage.repo().getBestWpmByMode(kPbModes[i].second);
            std::string wpmStr = "—";
            std::string accStr = " ";
            if (pbRes && pbRes->has_value()) {
                wpmStr = std::to_string(static_cast<int>((*pbRes)->wpm));
                accStr = std::to_string(static_cast<int>((*pbRes)->accuracy)) + "%";
            }
            pbCards.push_back(applyPanelBg(vbox(Elements{
                text(kPbModes[i].first) | color(th.sub) | hcenter,
                text(wpmStr) | bold | color(th.accent) | hcenter,
                text(accStr) | color(th.sub) | hcenter,
            })) | flex);
        }
        auto pbMatrix = hbox(std::move(pbCards));

        auto recentRes = storage.repo().getRecent(30);
        const auto recent = recentRes ? *recentRes : std::vector<SessionData>{};
        std::vector<WpmGraphPoint> trendPts;
        trendPts.reserve(recent.size());
        for (auto it = recent.rbegin(); it != recent.rend(); ++it) {
            trendPts.push_back(WpmGraphPoint{it->wpm, it->wpmRaw, 0});
        }

        const int termW = Terminal::Size().dimx;
        const int graphCols = std::clamp(termW - 14, 28, 86);
        const int graphRows = (tier == LayoutTier::Compact) ? 5 : 6;

        auto trendGraph = renderWpmGraph(
            trendPts,
            "wpm progression (last " + std::to_string(trendPts.size()) + " sessions)",
            false,
            graphCols,
            graphRows);

        Elements body;
        body.push_back(std::move(pbMatrix));
        body.push_back(text(""));
        body.push_back(std::move(trendGraph));

        if (tier != LayoutTier::Compact) {
            auto keyStatsRes = storage.repo().getKeyStats();
            const auto keyStats = keyStatsRes ? *keyStatsRes : std::vector<KeyStat>{};
            body.push_back(text(""));
            body.push_back(renderQwertyHeatmap(keyStats, th));
        }

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                filler(),
                vbox(std::move(body)),
                filler(),
            }) | flex),
            footer({"F1 / Esc: back to typing", "F2: history", "F4: settings", "F6: theme"}),
        }) | flex);
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([onMain = callbacks.onMain](Event event) {
        if (event == Event::Escape || event == Event::CtrlG) {
            if (onMain) onMain();
            return true;
        }
        return false;
    }));
}

} // namespace typr::ui
