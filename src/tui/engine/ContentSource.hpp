#pragma once

#include <typr/content.hpp>

#include <filesystem>
#include <memory>
#include <string_view>

namespace typr {

enum class ContentType {
    Sentences,
    CommonWords,
    RandomWords,
    File
};

struct ContentSource {
    /// Returns a built-in fallback pangram provider.
    static std::shared_ptr<IContentProvider> makeProvider();

    /// DB- or file-backed provider.
    static std::shared_ptr<IContentProvider> makeProvider(
        ContentType type,
        const std::filesystem::path& sentencesDb,
        const std::filesystem::path& wordsDb,
        const std::filesystem::path& filePath = {});

    static std::string_view label(ContentType type);
};

} // namespace typr
