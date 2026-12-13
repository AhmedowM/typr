#include "HistoryScreen.hpp"
#include "../Format.hpp"
#include "../Theme.hpp"
#include "../components/SettingsBar.hpp"
#include "../../storage/Storage.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace typr::ui {

ftxui::Component HistoryScreen(Storage& storage, HistoryScreenCallbacks callbacks) {
    using namespace ftxui;
    using ftxui::Event;

    struct HistoryState {
        std::vector<SessionData> sessions;
        int selectedIndex = 0;
    };
    auto state = std::make_shared<HistoryState>();

    auto fmtDate = [](const std::string& iso) -> std::string {
        if (iso.size() < 16) return iso;
        return iso.substr(5, 5) + " " + iso.substr(11, 5);
    };

    auto pad = [](const std::string& s, int w) -> std::string {
        if (static_cast<int>(s.size()) >= w) return s.substr(0, static_cast<size_t>(w));
        return s + std::string(static_cast<size_t>(w - static_cast<int>(s.size())), ' ');
    };

    auto renderer = Renderer(std::function<Element(bool)>([state, fmtDate, pad, &storage](bool) {
        const auto& th = activeTheme();

        if (auto res = storage.repo().getRecent(50)) {
            state->sessions = std::move(*res);
        }
        if (state->sessions.empty()) {
            state->selectedIndex = 0;
        } else if (state->selectedIndex >= static_cast<int>(state->sessions.size())) {
            state->selectedIndex = static_cast<int>(state->sessions.size()) - 1;
        }

        TopChromeState chrome{};
        chrome.activeTab = 2;
        chrome.showConfigStrip = false;

        Element body;
        if (state->sessions.empty()) {
            body = text("(no sessions recorded yet — finish a test to see history)")
                   | color(th.sub) | center | flex;
        } else {
            const int visible = (detectLayoutTier() == LayoutTier::Compact) ? 10 : 14;
            const int n = static_cast<int>(state->sessions.size());
            const int sel = state->selectedIndex;
            int start = std::max(0, sel - visible / 2);
            const int end = std::min(n, start + visible);
            if (end - start < visible && start > 0) {
                start = std::max(0, end - visible);
            }

            Elements rows;
            rows.push_back(
                text("  " + pad("mode", 10) + "  " + pad("wpm", 5) + "  " + pad("raw", 5) +
                     "  " + pad("acc", 5) + "  " + pad("cons", 5) + "  " + pad("c/i/e/m", 13) +
                     "  " + "date")
                | bold | color(th.sub));
            rows.push_back(separator() | color(th.panel));

            for (int i = start; i < end; ++i) {
                const auto& s = state->sessions[static_cast<size_t>(i)];
                const bool isSel = (i == sel);
                const std::string chars =
                    std::to_string(s.correctChars) + "/" +
                    std::to_string(s.incorrectChars) + "/" +
                    std::to_string(s.extraChars) + "/" +
                    std::to_string(s.missedChars);

                const std::string line = (isSel ? "> " : "  ") +
                    pad(s.mode, 10) + "  " +
                    pad(std::to_string(static_cast<int>(s.wpm)), 5) + "  " +
                    pad(std::to_string(static_cast<int>(s.wpmRaw)), 5) + "  " +
                    pad(std::to_string(static_cast<int>(s.accuracy)) + "%", 5) + "  " +
                    pad(std::to_string(static_cast<int>(s.consistency)) + "%", 5) + "  " +
                    pad(chars, 13) + "  " +
                    fmtDate(s.timestamp);

                Element row = text(line) | color(isSel ? th.accent : th.text);
                if (isSel) row = applyPanelBg(std::move(row)) | bold;
                rows.push_back(std::move(row));
            }

            if (n > visible) {
                rows.push_back(text(std::to_string(start + 1) + "-" + std::to_string(end) +
                                    " of " + std::to_string(n)) | color(th.sub) | center);
            }

            body = vbox(std::move(rows)) | flex;
        }

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                text(""),
                std::move(body),
            }) | flex),
            footer({"↑↓ / j k: navigate", "Del / d: delete", "F1 / Esc: back to typing"}),
        }) | flex);
    }));

    auto onMain = callbacks.onMain;
    return renderer | CatchEvent(std::function<bool(Event)>([state, &storage, onMain](Event event) {
        if (event == Event::Escape || event == Event::CtrlG) {
            if (onMain) onMain();
            return true;
        }
        const int n = static_cast<int>(state->sessions.size());
        if (n == 0) return false;

        if (event == Event::ArrowUp || event == Event::Character('k')) {
            if (state->selectedIndex > 0) --state->selectedIndex;
            return true;
        }
        if (event == Event::ArrowDown || event == Event::Character('j')) {
            if (state->selectedIndex + 1 < n) ++state->selectedIndex;
            return true;
        }
        if (event == Event::Delete || event == Event::Backspace || event == Event::Character('d')) {
            if (state->selectedIndex >= 0 && state->selectedIndex < n) {
                const auto id = state->sessions[static_cast<size_t>(state->selectedIndex)].id;
                [[maybe_unused]] auto del = storage.repo().deleteSession(id);
            }
            return true;
        }
        return false;
    }));
}

} // namespace typr::ui
