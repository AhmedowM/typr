#pragma once

#include "../../app/Settings.hpp"
#include "../components/SettingsBar.hpp"

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>

namespace typr::ui {

struct SettingsScreenCallbacks {
    std::function<void()> onSettingsChanged;
    std::function<void()> onClearHistory;
    std::function<void()> onBack;
};

ftxui::Component SettingsScreen(
    std::shared_ptr<UserSettings> settings,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    SettingsScreenCallbacks callbacks);

} // namespace typr::ui
