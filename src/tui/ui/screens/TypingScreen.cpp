#include "TypingScreen.hpp"
#include "../Format.hpp"
#include "../Theme.hpp"
#include "../components/StatBox.hpp"
#include "../components/SettingsBar.hpp"
#include "../../engine/EngineBridge.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <functional>
#include <string>

namespace typr::ui {

ftxui::Component TypingScreen(EngineBridge& engine, std::shared_ptr<TypingScreenState> state) {
    using namespace ftxui;
    using ftxui::Event;

    EngineBridge* enginePtr = &engine;

    auto renderer = Renderer(std::function<Element(bool)>([enginePtr, state](bool) {
        auto snap = enginePtr->getSnapshot();
        bool idle = snap.isIdle();

        Element textArea;
        if (idle) {
            textArea = text("Press [SPACE] or [ENTER] to start") | center | dim | flex;
        } else {
            const auto cursor = snap.cursorIndex;
            const auto len = snap.length();

            Elements chars;
            chars.reserve(len);
            for (size_t i = 0; i < len; ++i) {
                std::string glyph;
                typr::utf8::appendCodepoint(snap.codepoints[i], glyph);
                Element ch = text(glyph);
                if (i < cursor) {
                    if (snap.isIncorrectAt(i))
                        ch |= color(ERROR_RED) | bold;
                    else
                        ch |= color(SUCCESS_GREEN);
                } else if (i == cursor) {
                    ch |= bold | bgcolor(Color::White) | color(Color::Black);
                } else {
                    ch |= dim;
                }
                chars.push_back(ch);
            }

            textArea = hflow(chars) | flex;

            if (state->errorFlashActive.load(std::memory_order_acquire)) {
                auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();
                auto startMs = state->errorFlashStartMs.load(std::memory_order_acquire);
                if (nowMs - startMs < 100) {
                    textArea |= bgcolor(ERROR_RED);
                } else {
                    state->errorFlashActive.store(false, std::memory_order_release);
                }
            }
        }

        SettingsBarConfig cfg;
        cfg.modeLabel = state->modeLabel;
        cfg.timeoutLabel = state->timeoutLabel;
        cfg.showHints = state->showSettingsHints;
        auto settingsElem = SettingsBarElement(cfg);

        const auto& stats = snap.stats;
        auto elapsedStr = formatDuration(stats.duration);
        std::string accuracyStr = std::to_string(static_cast<int>(stats.accuracy)) + "%";
        std::string speedStr = std::to_string(static_cast<int>(stats.wpm));
        std::string rawStr = std::to_string(static_cast<int>(stats.wpmRaw));

        auto statsRow = hbox(Elements{
            StatBoxElement("TIME", elapsedStr) | flex,
            StatBoxElement("ACCURACY", accuracyStr) | flex,
            StatBoxElement("SPEED", speedStr) | flex,
            StatBoxElement("RAW SPD", rawStr) | flex,
        });

        return vbox(Elements{
            contain(vbox(Elements{
                settingsElem,
                textArea | borderRounded | flex,
                statsRow,
            }) | flex),
            footer({"Esc: Abort", "Ctrl+S: Mode", "Ctrl+T: Timeout", "Ctrl+G: Menu"}),
        });
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([enginePtr, state](Event event) {
        auto snap = enginePtr->getSnapshot();
        bool idle = snap.isIdle();

        if (event == Event::Escape) {
            if (!idle) enginePtr->stop();
            if (state->navigateToMain) state->navigateToMain();
            return true;
        }

        if (event == Event::CtrlG) {
            if (!idle) enginePtr->stop();
            if (state->navigateToMain) state->navigateToMain();
            return true;
        }

        if (idle) {
            if (event == Event::Character(' ') || event == Event::Return) {
                enginePtr->start();
                state->showIdleHint = false;
                return true;
            }
            if (event == Event::CtrlS) {
                auto mode = enginePtr->engine().mode();
                if (mode == EngineMode::Strict) {
                    enginePtr->engine().setMode(EngineMode::Flow);
                    state->modeLabel = "FLOW";
                } else {
                    enginePtr->engine().setMode(EngineMode::Strict);
                    state->modeLabel = "STRICT";
                }
                return true;
            }
            if (event == Event::CtrlT) {
                auto t = enginePtr->engine().timeout().count();
                if (t == 0) { enginePtr->engine().setTimeout(std::chrono::seconds{15}); state->timeoutLabel = "15s"; }
                else if (t == 15) { enginePtr->engine().setTimeout(std::chrono::seconds{30}); state->timeoutLabel = "30s"; }
                else if (t == 30) { enginePtr->engine().setTimeout(std::chrono::seconds{60}); state->timeoutLabel = "60s"; }
                else { enginePtr->engine().setTimeout(std::chrono::seconds{0}); state->timeoutLabel = "none"; }
                return true;
            }
            return false;
        }

        if (event == Event::Backspace) {
            enginePtr->backspacePress();
            return true;
        }

        if (event.is_character()) {
            auto ch = event.character();
            if (!ch.empty()) {
                enginePtr->keyPressUtf8(ch);
            }
            return true;
        }

        return false;
    }));
}

}
