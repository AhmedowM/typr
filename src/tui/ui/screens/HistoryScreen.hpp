#pragma once

#include "../components/SettingsBar.hpp"

#include <ftxui/component/component.hpp>
#include <functional>
#include <memory>

namespace typr {
class Storage;
}

namespace typr::ui {

struct HistoryScreenCallbacks {
    std::function<void()> onMain;
};

ftxui::Component HistoryScreen(
    Storage& storage,
    std::shared_ptr<ChromeHitBoxes> hitBoxes,
    HistoryScreenCallbacks callbacks);

} // namespace typr::ui
