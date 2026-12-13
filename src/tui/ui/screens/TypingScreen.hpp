#pragma once

#include "../../app/Settings.hpp"
#include "../components/SettingsBar.hpp"

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>
#include <string>

namespace typr {
class EngineBridge;
}

namespace typr::ui {

struct TypingScreenState {
    std::shared_ptr<UserSettings> settings;
    std::shared_ptr<ChromeHitBoxes> hitBoxes;
    std::string contentLabel = "common";
    std::function<void()> onRestart;
    std::function<void(TestMode)> onSetMode;
    std::function<void()> onCycleMode;
    std::function<void()> onCycleSubOption;
    std::function<void()> onCyclePolicy;
    std::function<void()> onTogglePunct;
    std::function<void()> onToggleNumbers;
    std::function<void()> onCycleContent;
    std::function<void()> onTogglePause;
    std::function<void()> onQuit;
};

ftxui::Component TypingScreen(EngineBridge& engine, std::shared_ptr<TypingScreenState> state);

} // namespace typr::ui
