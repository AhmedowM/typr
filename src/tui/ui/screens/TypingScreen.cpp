#include "TypingScreen.hpp"
#include "../Format.hpp"
#include "../Theme.hpp"
#include "../components/StatBox.hpp"
#include "../components/SettingsBar.hpp"
#include "../../engine/EngineBridge.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <array>
#include <functional>
#include <string>

namespace typr::ui {

namespace {

[[nodiscard]] std::string formatTestModeLabel(const TestMode& mode) {
    switch (mode.kind) {
        case TestModeKind::Time:  return "TIME " + std::to_string(mode.duration.count()) + "s";
        case TestModeKind::Words: return "WORDS " + std::to_string(mode.wordCount);
        case TestModeKind::Quote: return "QUOTE";
        case TestModeKind::Zen:   return "ZEN";
    }
    return "TIME 30s";
}

[[nodiscard]] std::string formatPolicyLabel(StopOnError policy) {
    switch (policy) {
        case StopOnError::Off:    return "OFF";
        case StopOnError::Letter: return "LETTER";
        case StopOnError::Word:   return "WORD";
    }
    return "OFF";
}

[[nodiscard]] std::string formatModifiersLabel(const TextModifiers& mods) {
    if (mods.punctuation && mods.numbers) return "punct+num";
    if (mods.punctuation) return "punct";
    if (mods.numbers) return "num";
    return "plain";
}

} // namespace

ftxui::Component TypingScreen(EngineBridge& engine, std::shared_ptr<TypingScreenState> state) {
    using namespace ftxui;
    using ftxui::Event;

    EngineBridge* enginePtr = &engine;

    auto renderer = Renderer(std::function<Element(bool)>([enginePtr, state](bool) {
        auto snap = enginePtr->getSnapshot();
        const bool isIdle = (snap.state == EngineState::Idle || snap.state == EngineState::Error);

        Element textArea;
        if (isIdle) {
            textArea = text("Press [SPACE] or [ENTER] to start") | center | dim | flex;
        } else {
            Elements wordElems;
            wordElems.reserve(snap.words.size());

            for (size_t wi = 0; wi < snap.words.size(); ++wi) {
                const Word& word = snap.words[wi];
                const bool isActiveWord = (wi == snap.activeWordIndex);
                const size_t dispLen = word.displayLength();

                Elements charElems;
                charElems.reserve(dispLen + 2);

                for (size_t ci = 0; ci < dispLen; ++ci) {
                    const char32_t cp = word.displayCharAt(ci);
                    std::string glyph;
                    utf8::appendCodepoint(cp, glyph);
                    Element ch = text(glyph);

                    if (isActiveWord && ci == snap.activeCharIndex) {
                        ch |= bold | bgcolor(Color::White) | color(Color::Black);
                    } else {
                        switch (word.charStateAt(ci)) {
                            case CharState::Correct:
                                ch |= color(SUCCESS_GREEN);
                                break;
                            case CharState::Incorrect:
                                ch |= color(ERROR_RED) | bold;
                                break;
                            case CharState::Extra:
                                ch |= color(ERROR_RED) | dim | underlined;
                                break;
                            case CharState::Missed:
                                ch |= color(ERROR_RED) | dim;
                                break;
                            case CharState::Pending:
                                ch |= dim;
                                break;
                        }
                    }
                    charElems.push_back(std::move(ch));
                }

                // Caret sitting at the end of the active word (or empty Zen word)
                if (isActiveWord && snap.activeCharIndex >= dispLen) {
                    charElems.push_back(text(" ") | bgcolor(Color::White) | color(Color::Black));
                } else {
                    charElems.push_back(text(" "));
                }

                wordElems.push_back(hbox(std::move(charElems)));
            }

            Element body = hflow(std::move(wordElems)) | flex;
            if (snap.quote.has_value() && (!snap.quote->author.empty() || !snap.quote->source.empty())) {
                std::string attr = "— ";
                if (!snap.quote->author.empty()) attr += snap.quote->author;
                if (!snap.quote->source.empty()) {
                    if (!snap.quote->author.empty()) attr += ", ";
                    attr += snap.quote->source;
                }
                body = vbox(Elements{
                    std::move(body),
                    text(attr) | dim | align_right,
                }) | flex;
            }
            textArea = std::move(body);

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

        const auto& tm = enginePtr->engine().testMode();
        SettingsBarConfig cfg;
        cfg.modeLabel = formatTestModeLabel(tm);
        cfg.policyLabel = formatPolicyLabel(enginePtr->engine().stopOnError());
        cfg.modifiersLabel = formatModifiersLabel(enginePtr->engine().modifiers());
        cfg.showHints = isIdle;
        auto settingsElem = SettingsBarElement(cfg);

        const auto& stats = snap.stats;
        std::string timeStr;
        if (tm.kind == TestModeKind::Time) {
            const auto rem = (snap.state == EngineState::Running || snap.state == EngineState::Paused)
                ? enginePtr->engine().remainingTime()
                : std::chrono::duration_cast<std::chrono::milliseconds>(tm.duration);
            timeStr = formatDuration(rem);
        } else {
            timeStr = formatDuration(stats.duration);
        }

        std::string accuracyStr = std::to_string(static_cast<int>(stats.accuracy)) + "%";
        std::string speedStr = std::to_string(static_cast<int>(stats.wpm));
        std::string rawStr = std::to_string(static_cast<int>(stats.wpmRaw));

        auto statsRow = hbox(Elements{
            StatBoxElement("TIME", timeStr) | flex,
            StatBoxElement("ACCURACY", accuracyStr) | flex,
            StatBoxElement("WPM", speedStr) | flex,
            StatBoxElement("RAW WPM", rawStr) | flex,
        });

        return vbox(Elements{
            contain(vbox(Elements{
                settingsElem,
                textArea | borderRounded | flex,
                statsRow,
            }) | flex),
            footer({"Esc: Abort", "Ctrl+W: Del Word", "Ctrl+T: Mode", "Ctrl+S: Policy", "Ctrl+G: Menu"}),
        });
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([enginePtr, state](Event event) {
        auto snap = enginePtr->getSnapshot();
        const bool isIdle = (snap.state == EngineState::Idle || snap.state == EngineState::Error);

        if (event == Event::Escape || event == Event::CtrlG) {
            if (!isIdle) enginePtr->stop();
            if (state->navigateToMain) state->navigateToMain();
            return true;
        }

        if (isIdle) {
            if (event == Event::Character(' ') || event == Event::Return) {
                enginePtr->start();
                state->showIdleHint = false;
                return true;
            }
            if (event == Event::CtrlS) {
                const auto cur = enginePtr->engine().stopOnError();
                const auto next = (cur == StopOnError::Off)
                    ? StopOnError::Letter
                    : (cur == StopOnError::Letter ? StopOnError::Word : StopOnError::Off);
                enginePtr->engine().setStopOnError(next);
                state->policyLabel = formatPolicyLabel(next);
                return true;
            }
            if (event == Event::CtrlT) {
                static const std::array<TestMode, 7> kPresets = {
                    TestMode::time(std::chrono::seconds{15}),
                    TestMode::time(std::chrono::seconds{30}),
                    TestMode::time(std::chrono::seconds{60}),
                    TestMode::words(10),
                    TestMode::words(25),
                    TestMode::quote(),
                    TestMode::zen(),
                };
                const auto& cur = enginePtr->engine().testMode();
                size_t idx = 0;
                for (size_t i = 0; i < kPresets.size(); ++i) {
                    if (kPresets[i] == cur) {
                        idx = (i + 1) % kPresets.size();
                        break;
                    }
                }
                enginePtr->engine().setTestMode(kPresets[idx]);
                state->modeLabel = formatTestModeLabel(kPresets[idx]);
                return true;
            }
            if (event == Event::CtrlP) {
                auto mods = enginePtr->engine().modifiers();
                mods.punctuation = !mods.punctuation;
                enginePtr->engine().setModifiers(mods);
                return true;
            }
            if (event == Event::CtrlN) {
                auto mods = enginePtr->engine().modifiers();
                mods.numbers = !mods.numbers;
                enginePtr->engine().setModifiers(mods);
                return true;
            }
            return false;
        }

        if (event == Event::CtrlW) {
            enginePtr->backspaceWord();
            return true;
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

} // namespace typr::ui
