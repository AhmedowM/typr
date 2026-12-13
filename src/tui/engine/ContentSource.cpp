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
    const ContentFilter& filter) {

    Result<std::shared_ptr<IContentProvider>> res = std::unexpected(Error{ErrorCode::InvalidArgument});

    switch (type) {
        case ContentType::Sentences: {
            ContentQuery q{};
            q.mode = ContentMode::Sentences;
            q.limit = filter.limitOverride > 0 ? filter.limitOverride : 5;
            if (!filter.difficulty.empty() && filter.difficulty != "all") {
                q.difficulty = filter.difficulty;
            }
            res = makeSqliteContentProvider(sentencesDb.string(), std::move(q));
            break;
        }
        case ContentType::CommonWords: {
            ContentQuery q{};
            q.mode = ContentMode::CommonWords;
            q.limit = filter.limitOverride > 0 ? filter.limitOverride : 60;
            q.minWordLength = filter.minWordLength;
            q.maxWordLength = filter.maxWordLength;
            res = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            break;
        }
        case ContentType::RandomWords: {
            ContentQuery q{};
            q.mode = ContentMode::RandomWords;
            q.limit = filter.limitOverride > 0 ? filter.limitOverride : 60;
            q.minWordLength = filter.minWordLength;
            q.maxWordLength = filter.maxWordLength;
            res = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            break;
        }
        case ContentType::WeakKeys: {
            ContentQuery q{};
            q.mode = ContentMode::RandomWords;
            q.limit = 180; // Larger candidate pool so weak-key filter finds plenty of matches
            q.minWordLength = filter.minWordLength;
            q.maxWordLength = filter.maxWordLength;
            auto baseRes = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            auto base = baseRes ? std::move(*baseRes) : makeProvider();
            res = makeWeakKeyProvider(std::move(base), filter.weakKeys);
            break;
        }
        case ContentType::File: {
            if (!filePath.empty()) {
                ContentQuery q{};
                q.mode = ContentMode::Sentences;
                q.limit = filter.limitOverride > 0 ? filter.limitOverride : 20;
                res = makeFileProvider(filePath.string(), std::move(q));
            }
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
        case ContentType::WeakKeys:    return "weak-keys";
        case ContentType::File:        return "file";
    }
    return "";
}

} // namespace typr
