#pragma once

#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace typr {
class EngineBridge;
}

namespace typr::ui {

struct TypingScreenState {
    std::atomic<bool> errorFlashActive{false};
    std::atomic<int64_t> errorFlashStartMs{0};
    bool showIdleHint = true;
    std::string modeLabel = "TIME 30s";
    std::string policyLabel = "OFF";
    bool showSettingsHints = true;
    std::function<void()> navigateToMain;
    std::function<void()> navigateToResults;
};

ftxui::Component TypingScreen(EngineBridge& engine, std::shared_ptr<TypingScreenState> state);

} // namespace typr::ui
