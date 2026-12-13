#include "ResultsScreen.hpp"
#include "../Format.hpp"
#include "../BigText.hpp"
#include "../Theme.hpp"
#include "../components/StatBox.hpp"
#include "../../engine/EngineBridge.hpp"
#include "../../storage/Storage.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace typr::ui {

namespace {

[[nodiscard]] std::string buildSparkline(const std::vector<TimelineSample>& timeline) {
    if (timeline.size() < 2) {
        return "";
    }
    static constexpr std::array<const char*, 8> kBars = {
        "\u2581", "\u2582", "\u2583", "\u2584", "\u2585", "\u2586", "\u2587", "\u2588"
    };
    double maxWpm = 1.0;
    for (const auto& s : timeline) {
        maxWpm = std::max(maxWpm, s.wpm);
    }
    std::string out;
    for (const auto& s : timeline) {
        const double ratio = std::clamp(s.wpm / maxWpm, 0.0, 1.0);
        const size_t idx = std::min<size_t>(kBars.size() - 1, static_cast<size_t>(ratio * 7.99));
        out += kBars[idx];
    }
    return out;
}

} // namespace

ftxui::Component ResultsScreen(EngineBridge& engine, Storage& storage, ResultsScreenCallbacks callbacks) {
    using namespace ftxui;
    using ftxui::Event;

    EngineBridge* enginePtr = &engine;
    Storage* storagePtr = &storage;
    auto onRestart = callbacks.onRestart;
    auto onNext = callbacks.onNext;
    auto onMain = callbacks.onMain;

    auto isNewBest = std::make_shared<bool>(false);
    {
        auto stats = engine.stats();
        auto bestRes = storage.repo().getBestWpm();
        *isNewBest = !bestRes || !bestRes->has_value() || stats.wpm > (*bestRes)->wpm;
    }

    auto renderer = Renderer(std::function<Element(bool)>([enginePtr, storagePtr, isNewBest](bool) {
        auto snap = enginePtr->getSnapshot();
        const auto& stats = snap.stats;
        const bool completed = (snap.finishReason == FinishReason::Completed);
        const bool timedOut = (snap.finishReason == FinishReason::TimedOut);

        const std::string title = completed ? "completed" : (timedOut ? "time up" : "stopped");
        auto headerElem = BigText::render(
            title,
            completed ? SUCCESS_GREEN : TIMEOUT_RED,
            true
        );

        Elements leftCol;
        if (*isNewBest) {
            leftCol.push_back(text("  NEW PERSONAL BEST!  ") | color(PB_ORANGE) | bold | center);
        }

        const auto timeStr = formatDuration(stats.duration);
        const std::string charsStr =
            std::to_string(stats.chars.correct) + "/" +
            std::to_string(stats.chars.incorrect) + "/" +
            std::to_string(stats.chars.extra) + "/" +
            std::to_string(stats.chars.missed);

        auto statsGrid = gridbox({
            {
                StatBoxElement("WPM", std::to_string(static_cast<int>(stats.wpm))),
                StatBoxElement("ACCURACY", std::to_string(static_cast<int>(stats.accuracy)) + "%"),
                StatBoxElement("CONSISTENCY", std::to_string(static_cast<int>(stats.consistency)) + "%"),
            },
            {
                StatBoxElement("RAW WPM", std::to_string(static_cast<int>(stats.wpmRaw))),
                StatBoxElement("TIME", timeStr),
                StatBoxElement("CHARS (C/I/E/M)", charsStr),
            },
        });

        leftCol.push_back(statsGrid | yflex);

        const std::string spark = buildSparkline(stats.timeline);
        if (!spark.empty()) {
            leftCol.push_back(hbox(Elements{
                text("WPM Trend: ") | dim,
                text(spark) | color(ACCENT_CYAN),
            }) | center);
        }

        auto leftPanel = vbox(std::move(leftCol)) | size(WIDTH, GREATER_THAN, 56);

        auto recentRes = storagePtr->repo().getRecent(5);
        auto recent = recentRes ? std::move(*recentRes) : std::vector<SessionData>{};
        Elements historyItems;
        for (const auto& s : recent) {
            std::string line = s.mode + "  " +
                std::to_string(static_cast<int>(s.wpm)) + " WPM  " +
                std::to_string(static_cast<int>(s.accuracy)) + "%  " +
                formatDuration(std::chrono::milliseconds{s.durationMs});
            historyItems.push_back(text(line));
        }
        if (historyItems.empty()) {
            historyItems.push_back(text("  (no sessions yet)") | dim | center);
        }

        auto rightPanel = vbox(Elements{
            text("Recent History") | color(PB_ORANGE) | bold | center,
            separator(),
            vbox(std::move(historyItems)) | flex,
        }) | borderRounded;

        return vbox(Elements{
            contain(vbox(Elements{
                headerElem,
                separator(),
                hbox(Elements{
                    leftPanel | flex_grow_factor(2),
                    rightPanel | flex_grow_factor(1),
                }) | size(HEIGHT, LESS_THAN, 12) | flex,
            }) | flex),
            footer({"Ctrl+R: Restart", "Ctrl+N: Next", "Esc: Menu"}),
        });
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([onRestart, onNext, onMain](Event event) {
        if (event == Event::Escape || event == Event::CtrlG) {
            if (onMain) onMain();
            return true;
        }
        if (event == Event::CtrlR) {
            if (onRestart) onRestart();
            return true;
        }
        if (event == Event::CtrlN) {
            if (onNext) onNext();
            return true;
        }
        return false;
    }));
}

} // namespace typr::ui
