#pragma once

#include "ContentLocator.hpp"
#include "../engine/EngineBridge.hpp"
#include "../ui/screens/TypingScreen.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

namespace typr {

class Storage;

enum class ScreenType {
    Typing = 0,
    Results,
    History,
    Stats,
    Info
};

class AppController {
public:
    AppController(ftxui::ScreenInteractive& screen, Storage& storage);
    ~AppController();

    AppController(const AppController&) = delete;
    AppController& operator=(const AppController&) = delete;

    ftxui::Component root();

private:
    void navigateTo(ScreenType screen);
    void tickLoop();
    void startDownloadIfNeeded(const ContentPaths& paths);
    void applyProviderSelection();
    void restartSession();

    ftxui::ScreenInteractive& m_screen;
    EngineBridge m_engine;
    Storage* m_storage;

    int m_activeTab = 0; // Monkeytype-instant: starts directly on ScreenType::Typing
    ftxui::Component m_root;

    ftxui::Component m_typingScreen;
    ftxui::Component m_resultsScreen;
    ftxui::Component m_historyScreen;
    ftxui::Component m_statsScreen;
    ftxui::Component m_infoScreen;

    std::shared_ptr<ui::TypingScreenState> m_typingState;

    ContentPaths m_contentPaths;
    size_t m_contentTypeIndex = 1; // 0=Sentences, 1=CommonWords, 2=RandomWords

    std::vector<CallbackHandle> m_engineHandles;

    std::thread m_tickThread;
    std::atomic<bool> m_tickRunning{true};
    std::atomic<bool> m_engineActive{false};
    std::atomic<bool> m_tickPending{false};

    std::thread m_downloadThread;
    std::atomic<bool> m_downloadRunning{false};
};

} // namespace typr
