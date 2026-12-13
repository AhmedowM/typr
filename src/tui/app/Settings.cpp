#include "Settings.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <string>
#include <string_view>

namespace typr {

namespace {

[[nodiscard]] std::string_view trim(std::string_view sv) noexcept {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n')) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n')) {
        sv.remove_suffix(1);
    }
    return sv;
}

[[nodiscard]] bool parseBool(std::string_view v, bool fallback) noexcept {
    if (v == "1" || v == "true" || v == "on" || v == "yes") return true;
    if (v == "0" || v == "false" || v == "off" || v == "no") return false;
    return fallback;
}

template <typename IntT>
[[nodiscard]] IntT parseInt(std::string_view v, IntT fallback) noexcept {
    IntT out = fallback;
    const auto [ptr, ec] = std::from_chars(v.data(), v.data() + v.size(), out);
    return (ec == std::errc{} && ptr == v.data() + v.size()) ? out : fallback;
}

[[nodiscard]] double parseDouble(std::string_view v, double fallback) noexcept {
    double out = fallback;
    const auto [ptr, ec] = std::from_chars(v.data(), v.data() + v.size(), out);
    return (ec == std::errc{} && ptr == v.data() + v.size()) ? out : fallback;
}

} // namespace

UserSettings SettingsStore::load(const std::filesystem::path& path) {
    UserSettings s{};
    std::ifstream in(path);
    if (!in.is_open()) {
        return s;
    }

    std::string modeKindStr = "time";
    int64_t durationSecs = 30;
    size_t wordCount = 25;

    std::string line;
    while (std::getline(in, line)) {
        const std::string_view sv = trim(line);
        if (sv.empty() || sv.front() == '#' || sv.front() == ';' || sv.front() == '[') {
            continue;
        }
        const size_t eq = sv.find('=');
        if (eq == std::string_view::npos) continue;

        const std::string_view key = trim(sv.substr(0, eq));
        const std::string_view val = trim(sv.substr(eq + 1));

        if (key == "mode_kind") modeKindStr = std::string(val);
        else if (key == "duration_seconds") durationSecs = std::clamp<int64_t>(parseInt<int64_t>(val, 30), 5, 600);
        else if (key == "word_count") wordCount = std::clamp<size_t>(parseInt<size_t>(val, 25), 5, 500);
        else if (key == "stop_on_error") {
            if (auto res = stopOnErrorFromString(val)) s.stopOnError = *res;
        } else if (key == "confidence_mode") {
            if (auto res = confidenceModeFromString(val)) s.confidenceMode = *res;
        } else if (key == "quick_restart") {
            if (val == "tab") s.quickRestart = QuickRestartKey::Tab;
            else if (val == "esc") s.quickRestart = QuickRestartKey::Esc;
            else if (val == "off") s.quickRestart = QuickRestartKey::Off;
        } else if (key == "content_type") {
            if (val == "sentences") s.contentType = ContentType::Sentences;
            else if (val == "common") s.contentType = ContentType::CommonWords;
            else if (val == "random") s.contentType = ContentType::RandomWords;
            else if (val == "weak-keys") s.contentType = ContentType::WeakKeys;
            else if (val == "file") s.contentType = ContentType::File;
        } else if (key == "difficulty") {
            s.difficulty = std::string(val);
        } else if (key == "min_word_length") {
            s.minWordLength = std::clamp<size_t>(parseInt<size_t>(val, 3), 0, 20);
        } else if (key == "max_word_length") {
            s.maxWordLength = std::clamp<size_t>(parseInt<size_t>(val, 8), 0, 30);
        } else if (key == "punctuation") {
            s.modifiers.punctuation = parseBool(val, false);
        } else if (key == "numbers") {
            s.modifiers.numbers = parseBool(val, false);
        } else if (key == "custom_file") {
            s.customFilePath = std::string(val);
        } else if (key == "min_wpm") {
            s.rules.minWpm = std::clamp(parseDouble(val, 0.0), 0.0, 300.0);
        } else if (key == "min_accuracy") {
            s.rules.minAccuracy = std::clamp(parseDouble(val, 0.0), 0.0, 100.0);
        } else if (key == "sudden_death") {
            s.rules.suddenDeath = parseBool(val, false);
        } else if (key == "theme_index") {
            s.themeIndex = parseInt<size_t>(val, 0);
        } else if (key == "caret_style") {
            s.caretStyle = (val == "underline") ? CaretStyle::Underline : CaretStyle::Block;
        } else if (key == "show_live_stats") {
            s.showLiveStats = parseBool(val, true);
        } else if (key == "dim_chrome") {
            s.dimChromeWhileTyping = parseBool(val, true);
        } else if (key == "auto_save") {
            s.autoSave = parseBool(val, true);
        }
    }

    if (modeKindStr == "words") s.testMode = TestMode::words(wordCount);
    else if (modeKindStr == "quote") s.testMode = TestMode::quote();
    else if (modeKindStr == "zen") s.testMode = TestMode::zen();
    else s.testMode = TestMode::time(std::chrono::seconds{durationSecs});

    return s;
}

bool SettingsStore::save(const std::filesystem::path& path, const UserSettings& s) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    const char* qr = (s.quickRestart == QuickRestartKey::Tab)
        ? "tab"
        : (s.quickRestart == QuickRestartKey::Esc ? "esc" : "off");

    out << "# typr user configuration\n"
        << "[behavior]\n"
        << "mode_kind=" << toString(s.testMode.kind) << "\n"
        << "duration_seconds=" << s.testMode.duration.count() << "\n"
        << "word_count=" << s.testMode.wordCount << "\n"
        << "stop_on_error=" << toString(s.stopOnError) << "\n"
        << "confidence_mode=" << toString(s.confidenceMode) << "\n"
        << "quick_restart=" << qr << "\n\n"
        << "[content]\n"
        << "content_type=" << ContentSource::label(s.contentType) << "\n"
        << "difficulty=" << s.difficulty << "\n"
        << "min_word_length=" << s.minWordLength << "\n"
        << "max_word_length=" << s.maxWordLength << "\n"
        << "punctuation=" << (s.modifiers.punctuation ? "true" : "false") << "\n"
        << "numbers=" << (s.modifiers.numbers ? "true" : "false") << "\n"
        << "custom_file=" << s.customFilePath << "\n\n"
        << "[challenge]\n"
        << "min_wpm=" << static_cast<int>(s.rules.minWpm) << "\n"
        << "min_accuracy=" << static_cast<int>(s.rules.minAccuracy) << "\n"
        << "sudden_death=" << (s.rules.suddenDeath ? "true" : "false") << "\n\n"
        << "[appearance]\n"
        << "theme_index=" << s.themeIndex << "\n"
        << "caret_style=" << (s.caretStyle == CaretStyle::Underline ? "underline" : "block") << "\n"
        << "show_live_stats=" << (s.showLiveStats ? "true" : "false") << "\n"
        << "dim_chrome=" << (s.dimChromeWhileTyping ? "true" : "false") << "\n\n"
        << "[data]\n"
        << "auto_save=" << (s.autoSave ? "true" : "false") << "\n";

    return out.good();
}

} // namespace typr
