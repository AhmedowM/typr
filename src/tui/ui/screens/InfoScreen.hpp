#pragma once

#include "../components/SettingsBar.hpp"

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>

namespace typr::ui {

struct InfoScreenCallbacks {
    std::function<void()> onMain;
};

ftxui::Component InfoScreen(
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    InfoScreenCallbacks callbacks);

} // namespace typr::ui
