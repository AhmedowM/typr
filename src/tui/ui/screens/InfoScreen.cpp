#include "InfoScreen.hpp"
#include "../Theme.hpp"
#include "../components/SettingsBar.hpp"
#include "version.hpp"
#include <typr.hpp>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>

namespace typr::ui {

ftxui::Component InfoScreen(
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    InfoScreenCallbacks callbacks) {

    using namespace ftxui;
    using ftxui::Event;

    auto renderer = Renderer(std::function<Element(bool)>([hitBoxes](bool) {
        const auto& th = activeTheme();

        TopChromeState chrome{};
        chrome.activeTab = 5;
        chrome.showConfigStrip = false;
        chrome.hitBoxes = hitBoxes.get();

        const std::string libtyprVer = std::string(typr::Version()());

        auto row = [&](const std::string& name, const std::string& ver, const std::string& desc) {
            return hbox(Elements{
                text(" " + name) | bold | color(th.accent) | size(WIDTH, EQUAL, 12),
                text(ver) | color(th.text) | size(WIDTH, EQUAL, 14),
                text(desc) | color(th.sub) | flex,
            });
        };

        auto card = applyPanelBg(vbox(Elements{
            text(""),
            row("typr", TYPR_VERSION, "Minimalist terminal typing trainer"),
            row("libtypr", "v" + libtyprVer, "C++23 word-based typing engine + prefixed C ABI"),
            row("ftxui", FTXUI_VERSION, "C++ terminal UI framework"),
            row("sqlite", SQLITE_VERSION, "Optional embedded session & key_stats storage"),
            text(""),
        }));

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                filler(),
                std::move(card),
                filler(),
            }) | flex),
            footer({"F1 / Esc: back to typing", "F4: settings", "F6: cycle theme"}),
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
