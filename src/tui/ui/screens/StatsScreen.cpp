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
#include <functional>
#include <string>
#include <vector>

namespace typr::ui {

ftxui::Component StatsScreen(Storage& storage, StatsScreenCallbacks callbacks) {
    using namespace ftxui;
    using ftxui::Event;

    auto renderer = Renderer(std::function<Element(bool)>([&storage](bool) {
        const auto& th = activeTheme();
        const LayoutTier tier = detectLayoutTier();

        TopChromeState chrome{};
        chrome.activeTab = 3;
        chrome.showConfigStrip = false;

        auto totalRes = storage.repo().getCount();
        auto avgRes = storage.repo().getAverageWpm();
        auto bestRes = storage.repo().getBestWpm();
        auto recentRes = storage.repo().getRecent(30);

        const int64_t total = totalRes ? *totalRes : 0;
        const double avgWpm = avgRes ? *avgRes : 0.0;
        const auto best = bestRes ? *bestRes : std::optional<SessionData>{std::nullopt};
        const auto recent = recentRes ? *recentRes : std::vector<SessionData>{};

        double avgConsistency = 0.0;
        if (!recent.empty()) {
            for (const auto& s : recent) avgConsistency += s.consistency;
            avgConsistency /= static_cast<double>(recent.size());
        }

        auto statCard = [&](const std::string& label, const std::string& val) {
            return applyPanelBg(vbox(Elements{
                text(" " + label) | color(th.sub),
                text(" " + val) | bold | color(th.accent),
            })) | flex;
        };

        auto summaryRow = hbox(Elements{
            statCard("sessions", std::to_string(total)),
            text("  "),
            statCard("best wpm", best ? std::to_string(static_cast<int>(best->wpm)) : "—"),
            text("  "),
            statCard("avg wpm", total > 0 ? std::to_string(static_cast<int>(avgWpm)) : "—"),
            text("  "),
            statCard("avg consistency", !recent.empty() ? (std::to_string(static_cast<int>(avgConsistency)) + "%") : "—"),
        });

        // Build chronological (oldest -> newest) WPM/Raw progression for the Braille graph
        std::vector<WpmGraphPoint> trendPts;
        trendPts.reserve(recent.size());
        for (auto it = recent.rbegin(); it != recent.rend(); ++it) {
            trendPts.push_back(WpmGraphPoint{it->wpm, it->wpmRaw, 0});
        }

        const int termW = Terminal::Size().dimx;
        const int graphCols = std::clamp(termW - 14, 28, 86);
        const int graphRows = (tier == LayoutTier::Compact) ? 6 : 10;

        auto trendGraph = renderWpmGraph(
            trendPts,
            "wpm progression (last " + std::to_string(trendPts.size()) + " sessions)",
            false,
            graphCols,
            graphRows);

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                filler(),
                std::move(summaryRow),
                text(""),
                std::move(trendGraph),
                filler(),
            }) | flex),
            footer({"F1 / Esc: back to typing", "F2: history", "F5: theme"}),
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
