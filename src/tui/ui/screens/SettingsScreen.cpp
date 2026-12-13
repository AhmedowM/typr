#include "SettingsScreen.hpp"
#include "../Theme.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace typr::ui {

namespace {

constexpr std::array<const char*, 5> kCategories = {
    "behavior", "content", "challenge", "appearance", "data"
};

constexpr std::array<const char*, 5> kDifficulties = {
    "all", "Easy", "Normal", "Hard", "Expert"
};

constexpr std::array<int, 5> kMinWpmOpts = {0, 40, 60, 80, 100};
constexpr std::array<int, 4> kMinAccOpts = {0, 90, 95, 98};

struct LocalState {
    int categoryIdx = 0;
    int rowIdx = 0;
    bool editingFilePath = false;
    bool confirmClear = false;
    std::string statusMsg;
    std::array<ftxui::Box, 5> catBoxes{};
};

[[nodiscard]] int rowCountForCategory(int cat) noexcept {
    switch (cat) {
        case 0: return 4; // behavior: mode, stop_on_error, confidence, quick_restart
        case 1: return 6; // content: source, difficulty, word_len, punct, num, custom_file
        case 2: return 3; // challenge: min_wpm, min_acc, sudden_death
        case 3: return 4; // appearance: theme, caret, live_stats, dim_chrome
        case 4: return 2; // data: auto_save, clear_history
        default: return 1;
    }
}

[[nodiscard]] std::string formatWordLenPreset(size_t minL, size_t maxL) {
    if (minL == 0 && maxL == 0) return "all";
    return std::to_string(minL) + "-" + std::to_string(maxL);
}

} // namespace

ftxui::Component SettingsScreen(
    std::shared_ptr<UserSettings> settings,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    SettingsScreenCallbacks callbacks) {

    using namespace ftxui;
    using ftxui::Event;

    auto st = std::make_shared<LocalState>();

    auto adjustCurrentRow = [settings, st, callbacks](int delta) {
        auto& s = *settings;
        st->confirmClear = false;
        st->statusMsg.clear();

        if (st->categoryIdx == 0) {
            // Behavior
            if (st->rowIdx == 0) {
                const int cur = std::to_underlying(s.testMode.kind);
                const int next = (cur + delta + 4) % 4;
                switch (static_cast<TestModeKind>(next)) {
                    case TestModeKind::Time:  s.testMode = TestMode::time(std::chrono::seconds{30}); break;
                    case TestModeKind::Words: s.testMode = TestMode::words(25); break;
                    case TestModeKind::Quote: s.testMode = TestMode::quote(); break;
                    case TestModeKind::Zen:   s.testMode = TestMode::zen(); break;
                }
            } else if (st->rowIdx == 1) {
                const int next = (std::to_underlying(s.stopOnError) + delta + 3) % 3;
                s.stopOnError = static_cast<StopOnError>(next);
            } else if (st->rowIdx == 2) {
                const int next = (std::to_underlying(s.confidenceMode) + delta + 3) % 3;
                s.confidenceMode = static_cast<ConfidenceMode>(next);
            } else if (st->rowIdx == 3) {
                const int next = (std::to_underlying(s.quickRestart) + delta + 3) % 3;
                s.quickRestart = static_cast<QuickRestartKey>(next);
            }
        } else if (st->categoryIdx == 1) {
            // Content
            if (st->rowIdx == 0) {
                const int next = (std::to_underlying(s.contentType) + delta + 5) % 5;
                s.contentType = static_cast<ContentType>(next);
            } else if (st->rowIdx == 1) {
                int idx = 0;
                for (int i = 0; i < static_cast<int>(kDifficulties.size()); ++i) {
                    if (s.difficulty == kDifficulties[static_cast<size_t>(i)]) { idx = i; break; }
                }
                idx = (idx + delta + static_cast<int>(kDifficulties.size())) % static_cast<int>(kDifficulties.size());
                s.difficulty = kDifficulties[static_cast<size_t>(idx)];
            } else if (st->rowIdx == 2) {
                static constexpr std::array<std::pair<size_t, size_t>, 4> kRanges = {{
                    {0, 0}, {3, 6}, {3, 8}, {4, 12}
                }};
                int idx = 2;
                for (int i = 0; i < 4; ++i) {
                    if (s.minWordLength == kRanges[static_cast<size_t>(i)].first &&
                        s.maxWordLength == kRanges[static_cast<size_t>(i)].second) {
                        idx = i;
                        break;
                    }
                }
                idx = (idx + delta + 4) % 4;
                s.minWordLength = kRanges[static_cast<size_t>(idx)].first;
                s.maxWordLength = kRanges[static_cast<size_t>(idx)].second;
            } else if (st->rowIdx == 3) {
                s.modifiers.punctuation = !s.modifiers.punctuation;
            } else if (st->rowIdx == 4) {
                s.modifiers.numbers = !s.modifiers.numbers;
            } else if (st->rowIdx == 5) {
                st->editingFilePath = true;
                return;
            }
        } else if (st->categoryIdx == 2) {
            // Challenge
            if (st->rowIdx == 0) {
                int idx = 0;
                for (int i = 0; i < static_cast<int>(kMinWpmOpts.size()); ++i) {
                    if (static_cast<int>(s.rules.minWpm) == kMinWpmOpts[static_cast<size_t>(i)]) { idx = i; break; }
                }
                idx = (idx + delta + static_cast<int>(kMinWpmOpts.size())) % static_cast<int>(kMinWpmOpts.size());
                s.rules.minWpm = static_cast<double>(kMinWpmOpts[static_cast<size_t>(idx)]);
            } else if (st->rowIdx == 1) {
                int idx = 0;
                for (int i = 0; i < static_cast<int>(kMinAccOpts.size()); ++i) {
                    if (static_cast<int>(s.rules.minAccuracy) == kMinAccOpts[static_cast<size_t>(i)]) { idx = i; break; }
                }
                idx = (idx + delta + static_cast<int>(kMinAccOpts.size())) % static_cast<int>(kMinAccOpts.size());
                s.rules.minAccuracy = static_cast<double>(kMinAccOpts[static_cast<size_t>(idx)]);
            } else if (st->rowIdx == 2) {
                s.rules.suddenDeath = !s.rules.suddenDeath;
            }
        } else if (st->categoryIdx == 3) {
            // Appearance
            if (st->rowIdx == 0) {
                const int next = (static_cast<int>(s.themeIndex) + delta + 5) % 5;
                s.themeIndex = static_cast<size_t>(next);
                setThemeIndex(s.themeIndex);
            } else if (st->rowIdx == 1) {
                s.caretStyle = (s.caretStyle == CaretStyle::Block) ? CaretStyle::Underline : CaretStyle::Block;
            } else if (st->rowIdx == 2) {
                s.showLiveStats = !s.showLiveStats;
            } else if (st->rowIdx == 3) {
                s.dimChromeWhileTyping = !s.dimChromeWhileTyping;
            }
        } else if (st->categoryIdx == 4) {
            // Data
            if (st->rowIdx == 0) {
                s.autoSave = !s.autoSave;
            } else if (st->rowIdx == 1) {
                if (!st->confirmClear) {
                    st->confirmClear = true;
                    st->statusMsg = "Press Enter again to clear all sessions & key stats";
                    return;
                }
                st->confirmClear = false;
                if (callbacks.onClearHistory) callbacks.onClearHistory();
                st->statusMsg = "History & key stats cleared";
                return;
            }
        }

        if (callbacks.onSettingsChanged) {
            callbacks.onSettingsChanged();
        }
    };

    auto renderer = Renderer(std::function<Element(bool)>([settings, hitBoxes, st](bool) {
        const auto& th = activeTheme();
        const auto& s = *settings;

        TopChromeState chrome{};
        chrome.activeTab = 4;
        chrome.showConfigStrip = false;
        chrome.hitBoxes = hitBoxes.get();

        // Category pill strip
        Elements catItems;
        for (int i = 0; i < static_cast<int>(kCategories.size()); ++i) {
            if (i > 0) catItems.push_back(text("   "));
            const bool active = (i == st->categoryIdx);
            catItems.push_back(
                text(kCategories[static_cast<size_t>(i)])
                | color(active ? th.accent : th.sub)
                | (active ? bold : nothing)
                | reflect(st->catBoxes[static_cast<size_t>(i)]));
        }
        auto catBar = applyPanelBg(hbox(Elements{
            text("  "),
            hbox(std::move(catItems)),
            text("  "),
        })) | hcenter;

        auto makeRow = [&](int idx, const std::string& name, const std::string& desc, const std::string& val, bool danger = false) {
            const bool sel = (idx == st->rowIdx);
            Element valElem = text(" " + val + " ")
                | color(sel ? th.caretFg : (danger ? th.error : th.accent))
                | (sel ? bgcolor(danger ? th.error : th.accent) : nothing)
                | bold;

            auto line = hbox(Elements{
                text(sel ? "> " : "  ") | color(th.accent),
                vbox(Elements{
                    text(name) | color(sel ? th.text : th.sub) | (sel ? bold : nothing),
                    text(desc) | color(th.sub) | dim,
                }) | flex,
                std::move(valElem) | vcenter,
            });
            return sel ? applyPanelBg(std::move(line)) : std::move(line);
        };

        Elements rows;
        if (st->categoryIdx == 0) {
            const char* qr = (s.quickRestart == QuickRestartKey::Tab) ? "Tab"
                           : (s.quickRestart == QuickRestartKey::Esc ? "Esc" : "Off");
            rows.push_back(makeRow(0, "test mode", "what defines session completion", s.testMode.label()));
            rows.push_back(makeRow(1, "stop on error", "caret advancement on wrong key", std::string(toString(s.stopOnError))));
            rows.push_back(makeRow(2, "confidence mode", "restrict backspace (off / on / max)", std::string(toString(s.confidenceMode))));
            rows.push_back(makeRow(3, "quick restart", "key for instant session restart", qr));
        } else if (st->categoryIdx == 1) {
            const std::string fileLabel = st->editingFilePath
                ? (s.customFilePath + "_")
                : (s.customFilePath.empty() ? "(press Enter to set)" : s.customFilePath);
            rows.push_back(makeRow(0, "content source", "word list, quotes, weak-keys drill, or file", std::string(ContentSource::label(s.contentType))));
            rows.push_back(makeRow(1, "quote difficulty", "filter sentences.db by difficulty", s.difficulty));
            rows.push_back(makeRow(2, "word length", "character length filter for words", formatWordLenPreset(s.minWordLength, s.maxWordLength)));
            rows.push_back(makeRow(3, "punctuation", "inject capitalization & punctuation", s.modifiers.punctuation ? "on" : "off"));
            rows.push_back(makeRow(4, "numbers", "inject realistic 1-4 digit numbers", s.modifiers.numbers ? "on" : "off"));
            rows.push_back(makeRow(5, "custom file path", "used when source = file (or --file)", fileLabel));
        } else if (st->categoryIdx == 2) {
            rows.push_back(makeRow(0, "minimum wpm", "fail if speed drops below target after 3s", s.rules.minWpm > 0 ? std::to_string(static_cast<int>(s.rules.minWpm)) : "off"));
            rows.push_back(makeRow(1, "minimum accuracy", "fail if accuracy drops below %", s.rules.minAccuracy > 0 ? (std::to_string(static_cast<int>(s.rules.minAccuracy)) + "%") : "off"));
            rows.push_back(makeRow(2, "sudden death", "fail on first mistyped character (Master)", s.rules.suddenDeath ? "on" : "off"));
        } else if (st->categoryIdx == 3) {
            rows.push_back(makeRow(0, "theme", "active color palette (also F6)", std::string(th.name)));
            rows.push_back(makeRow(1, "caret style", "block or underline cursor while typing", s.caretStyle == CaretStyle::Underline ? "underline" : "block"));
            rows.push_back(makeRow(2, "live wpm & acc", "show live metrics above the typing canvas", s.showLiveStats ? "show" : "hide"));
            rows.push_back(makeRow(3, "dim chrome", "fade header & footer while typing", s.dimChromeWhileTyping ? "on" : "off"));
        } else {
            rows.push_back(makeRow(0, "auto-save sessions", "persist completed runs to sessions.db", s.autoSave ? "on" : "off"));
            rows.push_back(makeRow(1, "clear history", "delete all saved sessions & key stats", st->confirmClear ? "CONFIRM?" : "clear", true));
        }

        Elements content;
        content.push_back(std::move(catBar));
        content.push_back(text(""));
        content.push_back(vbox(std::move(rows)));
        if (!st->statusMsg.empty()) {
            content.push_back(text(""));
            content.push_back(text(st->statusMsg) | color(th.accent) | center);
        }

        return applyThemeBg(vbox(Elements{
            contain(vbox(Elements{
                renderTopChrome(chrome),
                text(""),
                vbox(std::move(content)) | flex,
            }) | flex),
            footer({
                "Tab: category",
                "↑↓: select",
                "←→ / Enter: change",
                "F1 / Esc: back to typing",
            }),
        }) | flex);
    }));

    return renderer | CatchEvent(std::function<bool(Event)>([settings, st, adjustCurrentRow, callbacks](Event event) {
        if (st->editingFilePath) {
            if (event == Event::Return || event == Event::Escape) {
                st->editingFilePath = false;
                if (callbacks.onSettingsChanged) callbacks.onSettingsChanged();
                return true;
            }
            if (event == Event::Backspace) {
                if (!settings->customFilePath.empty()) {
                    settings->customFilePath.pop_back();
                }
                return true;
            }
            if (event.is_character()) {
                settings->customFilePath += event.character();
                return true;
            }
            return true;
        }

        if (event.is_mouse() && event.mouse().button == Mouse::Left && event.mouse().motion == Mouse::Pressed) {
            for (int i = 0; i < static_cast<int>(kCategories.size()); ++i) {
                if (st->catBoxes[static_cast<size_t>(i)].Contain(event.mouse().x, event.mouse().y)) {
                    st->categoryIdx = i;
                    st->rowIdx = 0;
                    st->confirmClear = false;
                    return true;
                }
            }
        }

        if (event == Event::Escape) {
            if (callbacks.onBack) callbacks.onBack();
            return true;
        }
        if (event == Event::Tab) {
            st->categoryIdx = (st->categoryIdx + 1) % static_cast<int>(kCategories.size());
            st->rowIdx = 0;
            st->confirmClear = false;
            return true;
        }
        if (event == Event::TabReverse) {
            st->categoryIdx = (st->categoryIdx - 1 + static_cast<int>(kCategories.size())) % static_cast<int>(kCategories.size());
            st->rowIdx = 0;
            st->confirmClear = false;
            return true;
        }

        const int maxRows = rowCountForCategory(st->categoryIdx);
        if (event == Event::ArrowUp || event == Event::Character('k')) {
            st->rowIdx = (st->rowIdx - 1 + maxRows) % maxRows;
            st->confirmClear = false;
            return true;
        }
        if (event == Event::ArrowDown || event == Event::Character('j')) {
            st->rowIdx = (st->rowIdx + 1) % maxRows;
            st->confirmClear = false;
            return true;
        }
        if (event == Event::ArrowRight || event == Event::Character('l') || event == Event::Return || event == Event::Character(' ')) {
            adjustCurrentRow(+1);
            return true;
        }
        if (event == Event::ArrowLeft || event == Event::Character('h')) {
            adjustCurrentRow(-1);
            return true;
        }
        return false;
    }));
}

} // namespace typr::ui
