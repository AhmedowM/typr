#include "AppController.hpp"
#include "Paths.hpp"
#include "../engine/ContentSource.hpp"
#include "../storage/Storage.hpp"
#include "../ui/Theme.hpp"
#include "../ui/screens/HistoryScreen.hpp"
#include "../ui/screens/InfoScreen.hpp"
#include "../ui/screens/ResultsScreen.hpp"
#include "../ui/screens/SettingsScreen.hpp"
#include "../ui/screens/StatsScreen.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <utility>

namespace typr {

namespace {
template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

constexpr std::array<ContentType, 5> kContentCycle = {
    ContentType::CommonWords,
    ContentType::RandomWords,
    ContentType::Sentences,
    ContentType::WeakKeys,
    ContentType::File,
};
} // namespace

void AppController::startDownloadIfNeeded(const ContentPaths& paths) {
    if (m_downloadRunning.load()) return;

    auto sentencesUrl = ContentLocator::downloadUrlSentences();
    auto wordsUrl = ContentLocator::downloadUrlWords();
    auto sDest = paths.sentencesDb;
    auto wDest = paths.wordsDb;

    m_downloadRunning = true;
    if (m_downloadThread.joinable()) {
        m_downloadThread.join();
    }
    m_downloadThread = std::thread([this, sentencesUrl, wordsUrl, sDest, wDest] {
        const bool sOk = ContentLocator::download(sentencesUrl, sDest);
        const bool wOk = ContentLocator::download(wordsUrl, wDest);
        if (sOk && wOk) {
            m_screen.Post([this, sDest, wDest] {
                m_contentPaths.found = true;
                m_contentPaths.sentencesDb = sDest;
                m_contentPaths.wordsDb = wDest;
                applyProviderSelection();
                if (m_engine.engine().state() != EngineState::Running) {
                    restartSession();
                }
            });
        }
        m_downloadRunning = false;
    });
}

std::vector<char32_t> AppController::extractWeakKeys() const {
    std::vector<char32_t> keys;
    auto ksRes = m_storage->repo().getKeyStats();
    if (!ksRes || ksRes->empty()) {
        return keys;
    }
    std::vector<KeyStat> letters;
    for (const auto& ks : *ksRes) {
        if (ks.codepoint >= U'a' && ks.codepoint <= U'z' && ks.total() >= 3) {
            letters.push_back(ks);
        }
    }
    std::ranges::sort(letters, [](const KeyStat& a, const KeyStat& b) {
        if (a.accuracy() != b.accuracy()) return a.accuracy() < b.accuracy();
        return a.avgLatencyMs() > b.avgLatencyMs();
    });
    const size_t take = std::min<size_t>(5, letters.size());
    for (size_t i = 0; i < take; ++i) {
        keys.push_back(letters[i].codepoint);
    }
    return keys;
}

void AppController::applySettingsToEngine() {
    auto& e = m_engine.engine();
    [[maybe_unused]] auto r1 = e.setTestMode(m_settings->testMode);
    e.setStopOnError(m_settings->stopOnError);
    e.setConfidenceMode(m_settings->confidenceMode);
    [[maybe_unused]] auto r2 = e.setModifiers(m_settings->modifiers);
    e.setRules(m_settings->rules);
    e.setAutoSave(m_storage->repoPtr(), m_settings->autoSave);
    ui::setThemeIndex(m_settings->themeIndex);
}

void AppController::saveSettings() {
    SettingsStore::save(Paths::settingsFile(), *m_settings);
}

void AppController::applyProviderSelection() {
    const auto modeKind = m_settings->testMode.kind;
    if (modeKind == TestModeKind::Zen) {
        m_typingState->contentLabel = "zen";
        return;
    }

    const ContentType effectiveType = (modeKind == TestModeKind::Quote && m_settings->contentType != ContentType::File)
        ? ContentType::Sentences
        : m_settings->contentType;

    m_typingState->contentLabel = std::string(ContentSource::label(effectiveType));

    ContentFilter filter{};
    filter.limitOverride = (modeKind == TestModeKind::Quote) ? 1 : 0;
    filter.difficulty = m_settings->difficulty;
    filter.minWordLength = m_settings->minWordLength;
    filter.maxWordLength = m_settings->maxWordLength;
    if (effectiveType == ContentType::WeakKeys) {
        filter.weakKeys = extractWeakKeys();
    }

    if (effectiveType == ContentType::File && !m_settings->customFilePath.empty()) {
        m_engine.setContentProvider(ContentSource::makeProvider(
            ContentType::File,
            m_contentPaths.sentencesDb,
            m_contentPaths.wordsDb,
            m_settings->customFilePath,
            filter));
        return;
    }

    if (!m_contentPaths.found) {
        m_engine.setContentProvider(ContentSource::makeProvider());
        return;
    }

    m_engine.setContentProvider(ContentSource::makeProvider(
        effectiveType,
        m_contentPaths.sentencesDb,
        m_contentPaths.wordsDb,
        m_settings->customFilePath,
        filter));
}

void AppController::restartSession() {
    m_engine.reset();
    applySettingsToEngine();
    applyProviderSelection();
    m_engine.start();
    m_engineActive.store(false, std::memory_order_release);
}

AppController::AppController(
    ftxui::ScreenInteractive& screen,
    Storage& storage,
    std::string cliFilePath)
    : m_screen(screen)
    , m_engine(TestMode::time(std::chrono::seconds{30}), StopOnError::Off)
    , m_storage(&storage)
    , m_settings(std::make_shared<UserSettings>(SettingsStore::load(Paths::settingsFile())))
    , m_hitBoxes(std::make_shared<ui::ChromeHitBoxes>()) {

    using namespace ftxui;
    using namespace ui;

    if (!cliFilePath.empty()) {
        m_settings->customFilePath = std::move(cliFilePath);
        m_settings->contentType = ContentType::File;
    }
    ui::setThemeIndex(m_settings->themeIndex);

    m_typingState = std::make_shared<TypingScreenState>();
    m_typingState->settings = m_settings;
    m_typingState->hitBoxes = m_hitBoxes;
    m_typingState->onRestart = [this] { restartSession(); };
    m_typingState->onQuit = [this] { m_screen.Exit(); };

    m_typingState->onSetMode = [this](TestMode mode) {
        m_settings->testMode = mode;
        saveSettings();
        restartSession();
    };

    m_typingState->onCycleMode = [this] {
        const auto cur = m_settings->testMode.kind;
        switch (cur) {
            case TestModeKind::Time:  m_settings->testMode = TestMode::words(25); break;
            case TestModeKind::Words: m_settings->testMode = TestMode::quote(); break;
            case TestModeKind::Quote: m_settings->testMode = TestMode::zen(); break;
            case TestModeKind::Zen:   m_settings->testMode = TestMode::time(std::chrono::seconds{30}); break;
        }
        saveSettings();
        restartSession();
    };

    m_typingState->onCycleSubOption = [this] {
        const auto& cur = m_settings->testMode;
        if (cur.kind == TestModeKind::Time) {
            const auto s = cur.duration.count();
            const int64_t next = (s == 15) ? 30 : (s == 30 ? 60 : 15);
            m_settings->testMode = TestMode::time(std::chrono::seconds{next});
            saveSettings();
            restartSession();
        } else if (cur.kind == TestModeKind::Words) {
            const size_t w = cur.wordCount;
            const size_t next = (w == 10) ? 25 : (w == 25 ? 50 : 10);
            m_settings->testMode = TestMode::words(next);
            saveSettings();
            restartSession();
        }
    };

    m_typingState->onCyclePolicy = [this] {
        const auto cur = m_settings->stopOnError;
        m_settings->stopOnError = (cur == StopOnError::Off)
            ? StopOnError::Letter
            : (cur == StopOnError::Letter ? StopOnError::Word : StopOnError::Off);
        applySettingsToEngine();
        saveSettings();
    };

    m_typingState->onTogglePunct = [this] {
        m_settings->modifiers.punctuation = !m_settings->modifiers.punctuation;
        saveSettings();
        restartSession();
    };

    m_typingState->onToggleNumbers = [this] {
        m_settings->modifiers.numbers = !m_settings->modifiers.numbers;
        saveSettings();
        restartSession();
    };

    m_typingState->onCycleContent = [this] {
        size_t idx = 0;
        for (size_t i = 0; i < kContentCycle.size(); ++i) {
            if (kContentCycle[i] == m_settings->contentType) {
                idx = (i + 1) % kContentCycle.size();
                break;
            }
        }
        m_settings->contentType = kContentCycle[idx];
        saveSettings();
        restartSession();
    };

    m_typingState->onTogglePause = [this] {
        const auto st = m_engine.engine().state();
        if (st == EngineState::Running) {
            if (m_engine.engine().pause()) {
                m_engineActive.store(false, std::memory_order_release);
            }
        } else if (st == EngineState::Paused) {
            if (m_engine.engine().resume()) {
                m_engineActive.store(true, std::memory_order_release);
            }
        }
    };

    m_contentPaths = ContentLocator::resolve();

    m_engineHandles.push_back(m_engine.engine().onEvent([this](const typr::Event& ev) {
        std::visit(Overloaded{
            [this](const StartedEvent&) {
                m_engineActive.store(true, std::memory_order_release);
            },
            [this](const FinishedEvent& e) {
                m_engineActive.store(false, std::memory_order_release);
                if (e.reason == FinishReason::Completed ||
                    e.reason == FinishReason::TimedOut ||
                    e.reason == FinishReason::Failed ||
                    (e.reason == FinishReason::Stopped &&
                     m_engine.engine().testMode().kind == TestModeKind::Zen &&
                     e.stats.totalKeystrokes > 0)) {
                    navigateTo(ScreenType::Results);
                }
            },
            [](const auto&) {},
        }, ev);
    }));

    m_typingScreen = TypingScreen(m_engine, m_typingState);

    ResultsScreenCallbacks resultsCB;
    resultsCB.onRestart = [this] { restartSession(); navigateTo(ScreenType::Typing); };
    resultsCB.onNext = [this] { restartSession(); navigateTo(ScreenType::Typing); };
    resultsCB.onMain = [this] { restartSession(); navigateTo(ScreenType::Typing); };
    m_resultsScreen = ResultsScreen(m_engine, *m_storage, m_hitBoxes, resultsCB);

    HistoryScreenCallbacks historyCB;
    historyCB.onMain = [this] { navigateTo(ScreenType::Typing); };
    m_historyScreen = HistoryScreen(*m_storage, m_hitBoxes, historyCB);

    StatsScreenCallbacks statsCB;
    statsCB.onMain = [this] { navigateTo(ScreenType::Typing); };
    m_statsScreen = StatsScreen(*m_storage, m_hitBoxes, statsCB);

    SettingsScreenCallbacks settingsCB;
    settingsCB.onSettingsChanged = [this] {
        saveSettings();
        restartSession();
    };
    settingsCB.onClearHistory = [this] {
        [[maybe_unused]] auto r1 = m_storage->repo().clearAll();
        [[maybe_unused]] auto r2 = m_storage->repo().clearKeyStats();
    };
    settingsCB.onBack = [this] { navigateTo(ScreenType::Typing); };
    m_settingsScreen = SettingsScreen(m_settings, m_hitBoxes, settingsCB);

    InfoScreenCallbacks infoCB;
    infoCB.onMain = [this] { navigateTo(ScreenType::Typing); };
    m_infoScreen = InfoScreen(m_hitBoxes, infoCB);

    auto tabs = Container::Tab({
        m_typingScreen,
        m_resultsScreen,
        m_historyScreen,
        m_statsScreen,
        m_settingsScreen,
        m_infoScreen,
    }, &m_activeTab);

    // Global F1-F6 navigation + mouse clicks on top nav & theme badge
    m_root = tabs | CatchEvent([this](ftxui::Event event) {
        if (event.is_mouse() && event.mouse().button == ftxui::Mouse::Left &&
            event.mouse().motion == ftxui::Mouse::Pressed) {
            const int mx = event.mouse().x;
            const int my = event.mouse().y;
            if (m_hitBoxes->navTabs[0].Contain(mx, my)) {
                if (m_activeTab == static_cast<int>(ScreenType::Results)) restartSession();
                navigateTo(ScreenType::Typing);
                return true;
            }
            if (m_hitBoxes->navTabs[1].Contain(mx, my)) { navigateTo(ScreenType::History); return true; }
            if (m_hitBoxes->navTabs[2].Contain(mx, my)) { navigateTo(ScreenType::Stats); return true; }
            if (m_hitBoxes->navTabs[3].Contain(mx, my)) { navigateTo(ScreenType::Settings); return true; }
            if (m_hitBoxes->navTabs[4].Contain(mx, my)) { navigateTo(ScreenType::Info); return true; }
            if (m_hitBoxes->themeBtn.Contain(mx, my)) {
                ui::cycleTheme();
                m_settings->themeIndex = ui::activeThemeIndex();
                saveSettings();
                return true;
            }
        }

        if (event == ftxui::Event::F1) {
            if (m_activeTab == static_cast<int>(ScreenType::Results)) restartSession();
            navigateTo(ScreenType::Typing);
            return true;
        }
        if (event == ftxui::Event::F2) { navigateTo(ScreenType::History); return true; }
        if (event == ftxui::Event::F3) { navigateTo(ScreenType::Stats); return true; }
        if (event == ftxui::Event::F4) { navigateTo(ScreenType::Settings); return true; }
        if (event == ftxui::Event::F5) { navigateTo(ScreenType::Info); return true; }
        if (event == ftxui::Event::F6) {
            ui::cycleTheme();
            m_settings->themeIndex = ui::activeThemeIndex();
            saveSettings();
            return true;
        }
        return false;
    });

    if (m_contentPaths.found) {
        restartSession();
    } else {
        restartSession();
        startDownloadIfNeeded(m_contentPaths);
    }

    m_tickThread = std::thread([this] { tickLoop(); });
}

AppController::~AppController() {
    m_tickRunning.store(false, std::memory_order_release);
    if (m_tickThread.joinable()) {
        m_tickThread.join();
    }
    m_downloadRunning.store(false, std::memory_order_release);
    if (m_downloadThread.joinable()) {
        m_downloadThread.join();
    }
}

ftxui::Component AppController::root() {
    return m_root;
}

void AppController::navigateTo(ScreenType screen) {
    m_activeTab = std::to_underlying(screen);
}

void AppController::tickLoop() {
    while (m_tickRunning.load(std::memory_order_acquire)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        if (!m_engineActive.load(std::memory_order_acquire)) {
            continue;
        }
        if (m_tickPending.exchange(true, std::memory_order_acq_rel)) {
            continue;
        }
        m_screen.Post([this] {
            m_tickPending.store(false, std::memory_order_release);
            if (m_engine.engine().state() == EngineState::Running) {
                m_engine.engine().tick();
                m_screen.PostEvent(ftxui::Event::Custom);
            }
        });
    }
}

} // namespace typr
