#pragma once

#include <typr/content.hpp>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace typr {

enum class ContentType {
    Sentences,
    CommonWords,
    RandomWords,
    WeakKeys,
    File
};

struct ContentFilter {
    size_t limitOverride = 0;
    std::string difficulty = "all";
    size_t minWordLength = 3;
    size_t maxWordLength = 8;
    std::vector<char32_t> weakKeys;
};

struct ContentSource {
    /// Returns a built-in fallback word provider.
    static std::shared_ptr<IContentProvider> makeProvider();

    /// JSON-, file-, or weak-key-backed provider with bounded chunk sizes for instant rendering.
    static std::shared_ptr<IContentProvider> makeProvider(
        ContentType type,
        const std::filesystem::path& quotesJson,
        const std::filesystem::path& wordsJson,
        const std::filesystem::path& filePath = {},
        const ContentFilter& filter = {});

    static std::string_view label(ContentType type);
};

} // namespace typr
