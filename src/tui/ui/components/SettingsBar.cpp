#include "SettingsBar.hpp"
#include "../Theme.hpp"
#include <ftxui/dom/elements.hpp>

namespace typr::ui {

ftxui::Element SettingsBarElement(const SettingsBarConfig& config) {
    std::string modeText = "TEST: [" + config.modeLabel + "]";
    std::string policyText = "STOP-ON-ERR: [" + config.policyLabel + "]";
    std::string modText = "MODS: [" + config.modifiersLabel + "]";

    if (config.showHints) {
        modeText += " (Ctrl+T)";
        policyText += " (Ctrl+S)";
        modText += " (Ctrl+P/N)";
    }

    return ftxui::hbox({
        ftxui::text(modeText) | ftxui::color(ColorLabel) | ftxui::center | ftxui::flex,
        ftxui::text(policyText) | ftxui::color(ColorLabel) | ftxui::center | ftxui::flex,
        ftxui::text(modText) | ftxui::color(ColorLabel) | ftxui::center | ftxui::flex,
    }) | ftxui::borderRounded | ftxui::color(ColorBorder)
      | ftxui::bgcolor(ColorCardBackground)
      | ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 3);
}

ftxui::Component SettingsBar(const SettingsBarConfig& config) {
    return ftxui::Renderer([=] {
        return SettingsBarElement(config);
    });
}

} // namespace typr::ui
