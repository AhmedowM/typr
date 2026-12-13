#pragma once

#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>

namespace typr::ui {

struct SettingsBarConfig {
    std::string modeLabel = "TIME 30s";
    std::string policyLabel = "OFF";
    std::string modifiersLabel = "plain";
    bool showHints = true;
};

ftxui::Element SettingsBarElement(const SettingsBarConfig& config);

ftxui::Component SettingsBar(const SettingsBarConfig& config);

} // namespace typr::ui
