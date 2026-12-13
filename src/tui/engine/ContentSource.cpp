#include "ContentSource.hpp"

namespace typr {

namespace {
constexpr std::string_view kFallbackText =
    "the quick brown fox jumps over the lazy dog "
    "pack my box with five dozen liquor jugs "
    "how vexingly quick daft zebras jump "
    "the five boxing wizards jump quickly "
    "sphinx of black quartz judge my vow "
    "two driven jocks help fax my big quiz "
    "five quacking zephyrs jolt my wax bed "
    "modern typing engine renders every frame below three milliseconds "
    "smooth focus rhythm clean words speed accuracy terminal flow zen "
    "craft light simple steady clear stream keyboard motion sharp";
} // namespace

std::shared_ptr<IContentProvider> ContentSource::makeProvider() {
    auto res = makeStringProvider(std::string(kFallbackText));
    return res ? std::move(*res) : nullptr;
}

std::shared_ptr<IContentProvider> ContentSource::makeProvider(
    ContentType type,
    const std::filesystem::path& sentencesDb,
    const std::filesystem::path& wordsDb,
    const std::filesystem::path& filePath,
    size_t limitOverride) {

    Result<std::shared_ptr<IContentProvider>> res = makeError(ErrorCode::InvalidArgument);

    switch (type) {
        case ContentType::Sentences: {
            ContentQuery q{};
            q.mode = ContentMode::Sentences;
            // Default to 5 sentences (~60-90 words) instead of 300 sentences (~5000 words)!
            q.limit = limitOverride > 0 ? limitOverride : 5;
            res = makeSqliteContentProvider(sentencesDb.string(), std::move(q));
            break;
        }
        case ContentType::CommonWords: {
            ContentQuery q{};
            q.mode = ContentMode::CommonWords;
            q.limit = limitOverride > 0 ? limitOverride : 60;
            q.minWordLength = 3;
            q.maxWordLength = 8;
            res = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            break;
        }
        case ContentType::RandomWords: {
            ContentQuery q{};
            q.mode = ContentMode::RandomWords;
            q.limit = limitOverride > 0 ? limitOverride : 60;
            q.minWordLength = 3;
            q.maxWordLength = 12;
            res = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            break;
        }
        case ContentType::File: {
            ContentQuery q{};
            q.mode = ContentMode::Sentences;
            q.limit = limitOverride > 0 ? limitOverride : 20;
            res = makeFileProvider(filePath.string(), std::move(q));
            break;
        }
    }

    return res ? std::move(*res) : makeProvider();
}

std::string_view ContentSource::label(ContentType type) {
    switch (type) {
        case ContentType::Sentences:   return "sentences";
        case ContentType::CommonWords: return "common";
        case ContentType::RandomWords: return "random";
        case ContentType::File:        return "file";
    }
    return "";
}

} // namespace typr
