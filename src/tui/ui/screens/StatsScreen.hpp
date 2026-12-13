#pragma once

#include "../components/SettingsBar.hpp"

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>

namespace typr {
class Storage;
}

namespace typr::ui {

struct StatsScreenCallbacks {
    std::function<void()> onMain;
};

ftxui::Component StatsScreen(
    Storage& storage,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    StatsScreenCallbacks callbacks);

} // namespace typr::ui
