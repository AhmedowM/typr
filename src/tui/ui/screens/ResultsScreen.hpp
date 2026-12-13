#pragma once

#include "../components/SettingsBar.hpp"

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>

namespace typr {
class EngineBridge;
class Storage;
}

namespace typr::ui {

struct ResultsScreenCallbacks {
    std::function<void()> onRestart;
    std::function<void()> onNext;
    std::function<void()> onMain;
};

ftxui::Component ResultsScreen(
    EngineBridge& engine,
    Storage& storage,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    ResultsScreenCallbacks callbacks);

} // namespace typr::ui
