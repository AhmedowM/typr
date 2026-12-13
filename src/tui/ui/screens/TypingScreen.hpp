#pragma once

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>
#include <string>

namespace typr {
class EngineBridge;
}

namespace typr::ui {

struct TypingScreenState {
    std::string contentLabel = "common";
    std::function<void()> onRestart;
    std::function<void()> onCycleMode;
    std::function<void()> onCycleSubOption;
    std::function<void()> onCyclePolicy;
    std::function<void()> onTogglePunct;
    std::function<void()> onToggleNumbers;
    std::function<void()> onCycleContent;
    std::function<void()> onQuit;
};

ftxui::Component TypingScreen(EngineBridge& engine, std::shared_ptr<TypingScreenState> state);

} // namespace typr::ui
