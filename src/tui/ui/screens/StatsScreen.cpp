#include "StatsScreen.hpp"
#include "../Theme.hpp"
#include "../BigText.hpp"
#include "../components/StatBox.hpp"
#include "../../storage/Storage.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <functional>
#include <string>

namespace typr {
namespace ui {

ftxui::Component StatsScreen(Storage& storage, StatsScreenCallbacks callbacks) {
    using namespace ftxui;
    using ftxui::Event;

    auto renderer = Renderer(std::function<Element(bool)>([&storage](bool) {
        auto totalRes = storage.repo().getCount();
        auto avgRes = storage.repo().getAverageWpm();
        auto bestRes = storage.repo().getBestWpm();

        const int64_t total = totalRes ? *totalRes : 0;
        const double avgWpm = avgRes ? *avgRes : 0.0;
        const auto best = bestRes ? *bestRes : std::optional<SessionData>{std::nullopt};

        std::string totalStr = std::to_string(total);
        std::string avgStr = total > 0
            ? std::to_string(static_cast<int>(avgWpm))
            : "\u2014";
        std::string bestStr = best.has_value()
            ? std::to_string(static_cast<int>(best->wpm))
            : "\u2014";

        auto graphPlaceholder = vbox(Elements{
            filler(),
            text("Graph Visualization Coming Soon") | dim | center,
            filler(),
        }) | borderRounded | flex;

        return vbox(Elements{
            contain(vbox(Elements{
                BigText::render("statistics", ACCENT_CYAN, true),
                separator(),
                hbox(Elements{
                    StatBoxElement("Total Sessions", totalStr) | flex,
                    StatBoxElement("Avg WPM", avgStr) | flex,
                    StatBoxElement("Best WPM", bestStr) | flex,
                }),
                graphPlaceholder,
            }) | flex),
            footer({"Esc: Menu"}),
        });
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([onMain = callbacks.onMain](Event event) {
        if (event == Event::Escape || event == Event::CtrlG) {
            if (onMain) onMain();
            return true;
        }
        return false;
    }));
}

}
}
