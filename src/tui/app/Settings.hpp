#pragma once

#include <typr.hpp>
#include "../engine/ContentSource.hpp"

#include <cstddef>
#include <filesystem>
#include <string>

namespace typr {

enum class CaretStyle {
    Block = 0,
    Underline
};

enum class QuickRestartKey {
    Tab = 0,
    Esc,
    Off
};

/**
 * @brief All user-configurable TUI and engine preferences persisted in settings.ini.
 */
struct UserSettings {
    // Behavior
    TestMode testMode = TestMode::time(std::chrono::seconds{30});
    StopOnError stopOnError = StopOnError::Off;
    ConfidenceMode confidenceMode = ConfidenceMode::Off;
    QuickRestartKey quickRestart = QuickRestartKey::Tab;

    // Content
    ContentType contentType = ContentType::CommonWords;
    std::string difficulty = "all"; // "all", "Easy", "Normal", "Hard", "Expert"
    size_t minWordLength = 3;
    size_t maxWordLength = 8;
    TextModifiers modifiers{};
    std::string customFilePath;

    // Challenge Rules
    SessionRules rules{};

    // Appearance
    size_t themeIndex = 0;
    CaretStyle caretStyle = CaretStyle::Block;
    bool showLiveStats = true;
    bool dimChromeWhileTyping = true;

    // Data
    bool autoSave = true;
};

/**
 * @brief Zero-dependency INI settings persistence (drop-in replaceable with glaze JSON later).
 */
class SettingsStore {
public:
    [[nodiscard]] static UserSettings load(const std::filesystem::path& path);
    static bool save(const std::filesystem::path& path, const UserSettings& s);
};

} // namespace typr
