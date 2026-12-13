#include "TypingScreen.hpp"
#include "../Format.hpp"
#include "../Theme.hpp"
#include "../components/SettingsBar.hpp"
#include "../../engine/EngineBridge.hpp"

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

struct WrappedLine {
    size_t startWord = 0;
    size_t endWord = 0; // exclusive
};

/**
 * @brief Wrap a small window of words around activeWordIndex into terminal-width lines.
 *
 * Complexity is O(windowSize) (~80 words max), guaranteeing < 1 ms even if
 * the session holds thousands of words.
 */
[[nodiscard]] std::vector<WrappedLine> wrapWindowedLines(
    std::span<const Word> words,
    size_t activeWordIndex,
    size_t maxWidth,
    size_t& outActiveLine) {

    std::vector<WrappedLine> lines;
    outActiveLine = 0;
    if (words.empty()) {
        return lines;
    }

    const size_t winStart = activeWordIndex > 35 ? activeWordIndex - 35 : 0;
    const size_t winEnd = std::min(words.size(), activeWordIndex + 55);

    size_t lineStart = winStart;
    size_t lineWidth = 0;

    for (size_t i = winStart; i < winEnd; ++i) {
        const size_t wLen = std::max<size_t>(1, words[i].displayLength()) + 1;
        if (lineWidth > 0 && lineWidth + wLen > maxWidth) {
            lines.push_back(WrappedLine{lineStart, i});
            lineStart = i;
            lineWidth = wLen;
        } else {
            lineWidth += wLen;
        }
        if (i == activeWordIndex) {
            outActiveLine = lines.size();
        }
    }
    if (lineStart < winEnd) {
        lines.push_back(WrappedLine{lineStart, winEnd});
    }
    return lines;
}

[[nodiscard]] ftxui::Element renderWordFast(
    const Word& word,
    bool isActive,
    size_t activeCharIndex,
    const ThemePalette& th) {

    using namespace ftxui;

    // Fast path 1: untyped future word -> 1 single text node
    if (!isActive && word.typed.empty() && !word.completed) {
        return text(word.targetUtf8 + " ") | color(th.sub);
    }
    // Fast path 2: completed perfectly correct word -> 1 single text node
    if (!isActive && word.completed && word.isCorrect()) {
        return text(word.targetUtf8 + " ") | color(th.text);
    }

    // Detailed per-character rendering (only for active word + erroneous words)
    const size_t dispLen = word.displayLength();
    Elements chars;
    chars.reserve(dispLen + 2);

    for (size_t ci = 0; ci < dispLen; ++ci) {
        std::string glyph;
        utf8::appendCodepoint(word.displayCharAt(ci), glyph);
        Element ch = text(glyph);

        if (isActive && ci == activeCharIndex) {
            ch |= bold | bgcolor(th.caretBg) | color(th.caretFg);
        } else {
            switch (word.charStateAt(ci)) {
                case CharState::Correct:
                    ch |= color(th.text);
                    break;
                case CharState::Incorrect:
                    ch |= color(th.error) | bold;
                    break;
                case CharState::Extra:
                    ch |= color(th.extra) | underlined;
                    break;
                case CharState::Missed:
                    ch |= color(th.error) | dim;
                    break;
                case CharState::Pending:
                    ch |= color(th.sub);
                    break;
            }
        }
        chars.push_back(std::move(ch));
    }

    if (isActive && activeCharIndex >= dispLen) {
        chars.push_back(text(" ") | bgcolor(th.caretBg) | color(th.caretFg));
    } else {
        chars.push_back(text(" "));
    }

    return hbox(std::move(chars));
}

} // namespace

ftxui::Component TypingScreen(EngineBridge& engine, std::shared_ptr<TypingScreenState> state) {
    using namespace ftxui;
    using ftxui::Event;

    EngineBridge* enginePtr = &engine;

    auto renderer = Renderer(std::function<Element(bool)>([enginePtr, state](bool) {
        const auto& th = activeTheme();
        const auto snap = enginePtr->engine().snapshotView(); // Zero-copy (~12 us)!
        const auto& tm = enginePtr->engine().testMode();
        const bool isRunning = (snap.state == EngineState::Running);

        TopChromeState chrome{};
        chrome.activeTab = 0;
        chrome.testMode = tm;
        chrome.stopOnError = enginePtr->engine().stopOnError();
        chrome.modifiers = enginePtr->engine().modifiers();
        chrome.contentLabel = state->contentLabel;
        chrome.isTypingActive = isRunning;
        chrome.showConfigStrip = true;

        // Live counter above the 3-line canvas
        std::string counterStr;
        if (tm.kind == TestModeKind::Time) {
            const auto remMs = isRunning
                ? enginePtr->engine().remainingTime().count()
                : std::chrono::duration_cast<std::chrono::milliseconds>(tm.duration).count();
            const int64_t secs = (remMs + 999) / 1000;
            counterStr = std::to_string(std::max<int64_t>(0, secs));
        } else if (tm.kind == TestModeKind::Words) {
            counterStr = std::to_string(snap.activeWordIndex) + "/" + std::to_string(snap.words.size());
        } else if (tm.kind == TestModeKind::Quote) {
            counterStr = "quote  " + std::to_string(snap.activeWordIndex) + "/" + std::to_string(snap.words.size());
        } else {
            counterStr = "zen  " + std::to_string(snap.activeWordIndex) + " words";
        }

        const std::string liveRight = isRunning
            ? (std::to_string(static_cast<int>(snap.stats.wpm)) + " wpm · " +
               std::to_string(static_cast<int>(snap.stats.accuracy)) + "%")
            : "start typing to begin";

        // 3-line smooth-scrolling word window
        const int termW = Terminal::Size().dimx;
        const size_t wrapWidth = static_cast<size_t>(std::clamp(termW - 10, 36, 86));

        size_t activeLineIdx = 0;
        const auto lines = wrapWindowedLines(snap.words, snap.activeWordIndex, wrapWidth, activeLineIdx);

        const size_t firstVisLine = activeLineIdx > 0 ? activeLineIdx - 1 : 0;
        const size_t lastVisLine = std::min(lines.size(), firstVisLine + 3);

        Elements lineElems;
        lineElems.reserve(3);
        for (size_t li = firstVisLine; li < lastVisLine; ++li) {
            Elements wordElems;
            wordElems.reserve(lines[li].endWord - lines[li].startWord);
            for (size_t wi = lines[li].startWord; wi < lines[li].endWord; ++wi) {
                wordElems.push_back(renderWordFast(
                    snap.words[wi],
                    wi == snap.activeWordIndex,
                    snap.activeCharIndex,
                    th));
            }
            lineElems.push_back(hbox(std::move(wordElems)));
        }
        while (lineElems.size() < 3) {
            lineElems.push_back(text(" "));
        }

        Elements canvasBlock;
        canvasBlock.push_back(hbox(Elements{
            text(counterStr) | bold | color(th.accent),
            filler(),
            text(liveRight) | color(th.sub),
        }));
        canvasBlock.push_back(text(""));
        canvasBlock.push_back(vbox(std::move(lineElems)));

        if (snap.quote.has_value() && (!snap.quote->author.empty() || !snap.quote->source.empty())) {
            std::string attr = "— ";
            if (!snap.quote->author.empty()) attr += snap.quote->author;
            if (!snap.quote->source.empty()) {
                if (!snap.quote->author.empty()) attr += ", ";
                attr += snap.quote->source;
            }
            canvasBlock.push_back(text(""));
            canvasBlock.push_back(text(attr) | color(th.sub) | align_right);
        }

        auto typingArea = vbox(std::move(canvasBlock))
            | size(WIDTH, LESS_THAN, static_cast<int>(wrapWidth) + 2)
            | center;

        Element foot = footer({
            "Tab: restart",
            "Ctrl+W: del word",
            "Alt+M: mode",
            "Alt+V: preset",
            "Alt+P/N: punct/num",
            "Esc: quit",
        });
        if (isRunning) {
            foot |= dim;
        }

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                filler(),
                std::move(typingArea),
                filler(),
            }) | flex),
            std::move(foot),
        }) | flex);
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([enginePtr, state](Event event) {
        const auto curState = enginePtr->engine().state();

        // Tab -> Instant Monkeytype restart
        if (event == Event::Tab) {
            if (state->onRestart) state->onRestart();
            return true;
        }

        // Esc -> stop Zen session (shows results) or quit if Ready/Idle
        if (event == Event::Escape) {
            if (curState == EngineState::Running && enginePtr->engine().testMode().kind == TestModeKind::Zen) {
                enginePtr->stop();
                return true;
            }
            if (curState == EngineState::Running) {
                if (state->onRestart) state->onRestart();
                return true;
            }
            if (state->onQuit) state->onQuit();
            return true;
        }

        // Ctrl+W -> delete active word
        if (event == Event::CtrlW) {
            enginePtr->backspaceWord();
            return true;
        }

        // Config shortcuts (available anytime while not mid-word, or via Alt/F-keys)
        if (event == Event::Special("\x1bm") || event == Event::Special("\x1bM")) { // Alt+M: cycle mode
            if (state->onCycleMode) state->onCycleMode();
            return true;
        }
        if (event == Event::Special("\x1bv") || event == Event::Special("\x1bV")) { // Alt+V: cycle 15/30/60 or 10/25/50
            if (state->onCycleSubOption) state->onCycleSubOption();
            return true;
        }
        if (event == Event::Special("\x1b" "e") || event == Event::Special("\x1b" "E")) { // Alt+E: stop-on-error
            if (state->onCyclePolicy) state->onCyclePolicy();
            return true;
        }
        if (event == Event::Special("\x1bp") || event == Event::Special("\x1bP")) { // Alt+P: punctuation
            if (state->onTogglePunct) state->onTogglePunct();
            return true;
        }
        if (event == Event::Special("\x1bn") || event == Event::Special("\x1bN")) { // Alt+N: numbers
            if (state->onToggleNumbers) state->onToggleNumbers();
            return true;
        }

        if (event == Event::Backspace) {
            enginePtr->backspacePress();
            return true;
        }

        if (event.is_character()) {
            const auto ch = event.character();
            if (!ch.empty()) {
                if (curState == EngineState::Idle || curState == EngineState::Finished || curState == EngineState::Error) {
                    enginePtr->start();
                }
                enginePtr->keyPressUtf8(ch);
            }
            return true;
        }

        return false;
    }));
}

} // namespace typr::ui
