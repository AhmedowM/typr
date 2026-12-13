#include "AppController.hpp"
#include "Paths.hpp"
#include "../engine/ContentSource.hpp"
#include "../storage/Storage.hpp"
#include "../ui/Theme.hpp"
#include "../ui/screens/HistoryScreen.hpp"
#include "../ui/screens/InfoScreen.hpp"
#include "../ui/screens/ResultsScreen.hpp"
#include "../ui/screens/StatsScreen.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <array>
#include <chrono>
#include <functional>

namespace typr {

namespace {
constexpr std::array<ContentType, 3> kContentCycle = {
    ContentType::Sentences,
    ContentType::CommonWords,
    ContentType::RandomWords,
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

void AppController::applyProviderSelection() {
    const auto modeKind = m_engine.engine().testMode().kind;
    if (modeKind == TestModeKind::Zen) {
        m_typingState->contentLabel = "zen";
        return;
    }

    const ContentType effectiveType = (modeKind == TestModeKind::Quote)
        ? ContentType::Sentences
        : kContentCycle[m_contentTypeIndex % kContentCycle.size()];

    m_typingState->contentLabel = std::string(ContentSource::label(effectiveType));

    if (!m_contentPaths.found) {
        m_engine.setContentProvider(ContentSource::makeProvider());
        return;
    }

    const size_t limit = (modeKind == TestModeKind::Quote) ? 1 : 0;
    m_engine.setContentProvider(ContentSource::makeProvider(
        effectiveType,
        m_contentPaths.sentencesDb,
        m_contentPaths.wordsDb,
        {},
        limit));
}

void AppController::restartSession() {
    m_engine.reset();
    applyProviderSelection();
    m_engine.start();
    m_engineActive.store(false, std::memory_order_release);
}

AppController::AppController(ftxui::ScreenInteractive& screen, Storage& storage)
    : m_screen(screen)
    , m_engine(TestMode::time(std::chrono::seconds{30}), StopOnError::Off)
    , m_storage(&storage) {

    using namespace ftxui;
    using namespace ui;

    m_typingState = std::make_shared<TypingScreenState>();
    m_typingState->onRestart = [this] { restartSession(); };
    m_typingState->onQuit = [this] { m_screen.Exit(); };

    m_typingState->onCycleMode = [this] {
        const auto cur = m_engine.engine().testMode().kind;
        TestMode next = TestMode::time(std::chrono::seconds{30});
        switch (cur) {
            case TestModeKind::Time:  next = TestMode::words(25); break;
            case TestModeKind::Words: next = TestMode::quote(); break;
            case TestModeKind::Quote: next = TestMode::zen(); break;
            case TestModeKind::Zen:   next = TestMode::time(std::chrono::seconds{30}); break;
        }
        m_engine.engine().setTestMode(next);
        restartSession();
    };

    m_typingState->onCycleSubOption = [this] {
        const auto& cur = m_engine.engine().testMode();
        if (cur.kind == TestModeKind::Time) {
            const auto s = cur.duration.count();
            const int64_t next = (s == 15) ? 30 : (s == 30 ? 60 : 15);
            m_engine.engine().setTestMode(TestMode::time(std::chrono::seconds{next}));
            restartSession();
        } else if (cur.kind == TestModeKind::Words) {
            const size_t w = cur.wordCount;
            const size_t next = (w == 10) ? 25 : (w == 25 ? 50 : 10);
            m_engine.engine().setTestMode(TestMode::words(next));
            restartSession();
        }
    };

    m_typingState->onCyclePolicy = [this] {
        const auto cur = m_engine.engine().stopOnError();
        const auto next = (cur == StopOnError::Off)
            ? StopOnError::Letter
            : (cur == StopOnError::Letter ? StopOnError::Word : StopOnError::Off);
        m_engine.engine().setStopOnError(next);
    };

    m_typingState->onTogglePunct = [this] {
        auto mods = m_engine.engine().modifiers();
        mods.punctuation = !mods.punctuation;
        m_engine.engine().setModifiers(mods);
        restartSession();
    };

    m_typingState->onToggleNumbers = [this] {
        auto mods = m_engine.engine().modifiers();
        mods.numbers = !mods.numbers;
        m_engine.engine().setModifiers(mods);
        restartSession();
    };

    m_typingState->onCycleContent = [this] {
        m_contentTypeIndex = (m_contentTypeIndex + 1) % kContentCycle.size();
        restartSession();
    };

    m_contentPaths = ContentLocator::resolve();
    m_engine.engine().setAutoSave(m_storage->repoPtr(), true);

    // All engine events fire synchronously on the FTXUI main thread!
    m_engineHandles.push_back(m_engine.engine().onEvent([this](const typr::Event& ev) {
        std::visit([this](const auto& e) {
            using T = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<T, StartedEvent>) {
                m_engineActive.store(true, std::memory_order_release);
            } else if constexpr (std::is_same_v<T, FinishedEvent>) {
                m_engineActive.store(false, std::memory_order_release);
                if (e.reason == FinishReason::Completed ||
                    e.reason == FinishReason::TimedOut ||
                    (e.reason == FinishReason::Stopped &&
                     m_engine.engine().testMode().kind == TestModeKind::Zen &&
                     e.stats.totalKeystrokes > 0)) {
                    navigateTo(ScreenType::Results);
                }
            }
        }, ev);
    }));

    m_typingScreen = TypingScreen(m_engine, m_typingState);

    ResultsScreenCallbacks resultsCB;
    resultsCB.onRestart = [this] {
        restartSession();
        navigateTo(ScreenType::Typing);
    };
    resultsCB.onNext = [this] {
        restartSession();
        navigateTo(ScreenType::Typing);
    };
    resultsCB.onMain = [this] {
        restartSession();
        navigateTo(ScreenType::Typing);
    };
    m_resultsScreen = ResultsScreen(m_engine, *m_storage, resultsCB);

    HistoryScreenCallbacks historyCB;
    historyCB.onMain = [this] { navigateTo(ScreenType::Typing); };
    m_historyScreen = HistoryScreen(*m_storage, historyCB);

    StatsScreenCallbacks statsCB;
    statsCB.onMain = [this] { navigateTo(ScreenType::Typing); };
    m_statsScreen = StatsScreen(*m_storage, statsCB);

    InfoScreenCallbacks infoCB;
    infoCB.onMain = [this] { navigateTo(ScreenType::Typing); };
    m_infoScreen = InfoScreen(infoCB);

    auto tabs = Container::Tab({
        m_typingScreen,
        m_resultsScreen,
        m_historyScreen,
        m_statsScreen,
        m_infoScreen,
    }, &m_activeTab);

    // Global function-key navigation & theme/content shortcuts
    m_root = tabs | CatchEvent([this](ftxui::Event event) {
        if (event == ftxui::Event::F1) {
            if (m_activeTab == static_cast<int>(ScreenType::Results)) {
                restartSession();
            }
            navigateTo(ScreenType::Typing);
            return true;
        }
        if (event == ftxui::Event::F2) {
            navigateTo(ScreenType::History);
            return true;
        }
        if (event == ftxui::Event::F3) {
            navigateTo(ScreenType::Stats);
            return true;
        }
        if (event == ftxui::Event::F4) {
            navigateTo(ScreenType::Info);
            return true;
        }
        if (event == ftxui::Event::F5) {
            ui::cycleTheme();
            return true;
        }
        if (event == ftxui::Event::F6) {
            if (m_typingState->onCycleContent) m_typingState->onCycleContent();
            return true;
        }
        return false;
    });

    // Monkeytype-instant: load initial words immediately so user can type on frame 1!
    if (m_contentPaths.found) {
        restartSession();
    } else {
        restartSession(); // Fallback pangram immediately ready while DB downloads in background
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
    m_activeTab = static_cast<int>(screen);
}

void AppController::tickLoop() {
    while (m_tickRunning.load(std::memory_order_acquire)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        // Coalesced main-thread tick: zero data races, zero Event::Custom queue flooding!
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
