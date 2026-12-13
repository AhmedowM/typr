#include "ContentSource.hpp"

namespace typr {

namespace {
constexpr std::string_view kFallbackText =
    "The quick brown fox jumps over the lazy dog. "
    "Pack my box with five dozen liquor jugs. "
    "How vexingly quick daft zebras jump. "
    "The five boxing wizards jump quickly. "
    "Sphinx of black quartz, judge my vow. "
    "Two driven jocks help fax my big quiz. "
    "Five quacking zephyrs jolt my wax bed. "
    "The public was amazed to view the quick ascent of the flying machine. "
    "A quivering ghost wrote letters of love and madness on the wall. "
    "The scholar carefully examined the ancient manuscript in the dim light.";
} // namespace

std::shared_ptr<IContentProvider> ContentSource::makeProvider() {
    auto res = makeStringProvider(std::string(kFallbackText));
    return res ? std::move(*res) : nullptr;
}

std::shared_ptr<IContentProvider> ContentSource::makeProvider(
    ContentType type,
    const std::filesystem::path& sentencesDb,
    const std::filesystem::path& wordsDb,
    const std::filesystem::path& filePath) {

    Result<std::shared_ptr<IContentProvider>> res = makeError(ErrorCode::InvalidArgument);

    switch (type) {
        case ContentType::Sentences: {
            ContentQuery q{};
            q.mode = ContentMode::Sentences;
            res = makeSqliteContentProvider(sentencesDb.string(), std::move(q));
            break;
        }
        case ContentType::CommonWords: {
            ContentQuery q{};
            q.mode = ContentMode::CommonWords;
            q.minWordLength = 3;
            q.maxWordLength = 8;
            res = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            break;
        }
        case ContentType::RandomWords: {
            ContentQuery q{};
            q.mode = ContentMode::RandomWords;
            q.minWordLength = 3;
            q.maxWordLength = 12;
            res = makeSqliteContentProvider(wordsDb.string(), std::move(q));
            break;
        }
        case ContentType::File: {
            ContentQuery q{};
            q.mode = ContentMode::Sentences;
            res = makeFileProvider(filePath.string(), std::move(q));
            break;
        }
    }

    return res ? std::move(*res) : makeProvider();
}

std::string_view ContentSource::label(ContentType type) {
    switch (type) {
        case ContentType::Sentences:   return "Sentences";
        case ContentType::CommonWords: return "Common Words";
        case ContentType::RandomWords: return "Random Words";
        case ContentType::File:        return "File";
    }
    return "";
}

} // namespace typr
