#include <typr.h>
#include <typr.hpp>

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static void testJsonContentPack() {
    // 1. In-memory JSON words pack
    const std::string wordsJson = R"({"language":"en","words":["a","to","code","typing","keyboard"]})";
    typr::ContentQuery q{};
    q.mode = typr::ContentMode::CommonWords;
    q.limit = 2;
    q.minWordLength = 3;
    q.maxWordLength = 6;

    auto provRes = typr::makeJsonStringContentProvider(wordsJson, q);
    assert(provRes.has_value());
    auto chunk = (*provRes)->nextChunk();
    assert(chunk.has_value());
    assert(chunk->text == "code typing");

    // 2. Real asset packs (words_en.json & quotes_en.json)
    const fs::path assetsDir{TYPR_ASSETS_CONTENT_DIR};
    {
        typr::ContentQuery wq{};
        wq.mode = typr::ContentMode::RandomWords;
        wq.limit = 15;
        auto wProv = typr::makeJsonContentProvider((assetsDir / "words_en.json").string(), wq);
        assert(wProv.has_value());
        auto wChunk = (*wProv)->nextChunk();
        assert(wChunk.has_value());
        assert(!wChunk->text.empty());
    }
    {
        typr::ContentQuery qq{};
        qq.mode = typr::ContentMode::Sentences;
        qq.limit = 1;
        qq.difficulty = "Normal";
        auto qProv = typr::makeJsonContentProvider((assetsDir / "quotes_en.json").string(), qq);
        assert(qProv.has_value());
        auto qChunk = (*qProv)->nextChunk();
        assert(qChunk.has_value());
        assert(!qChunk->text.empty());
        assert(qChunk->quote.has_value());
        assert(!qChunk->quote->author.empty());
    }

    // 3. C ABI JSON string provider
    TyprContentQuery cq{};
    cq.mode = TYPR_CONTENT_COMMON_WORDS;
    cq.limit = 2;
    TyprContentProvider* cProv = typr_content_from_json_string(wordsJson.c_str(), &cq);
    assert(cProv != nullptr);
    typr_content_destroy(cProv);
}

static void testJsonRepository() {
    const fs::path tempDir = fs::temp_directory_path() / "typr_test_json_repo";
    std::error_code ec;
    fs::remove_all(tempDir, ec);

    {
        auto repoRes = typr::openJsonRepository(tempDir.string());
        assert(repoRes.has_value());
        auto repo = *repoRes;

        typr::SessionData s1{};
        s1.timestamp = "2026-12-14T00:00:00";
        s1.mode = "time:30";
        s1.correctChars = 150;
        s1.durationMs = 30000;
        s1.wpm = 60.0;
        s1.wpmRaw = 62.0;
        s1.accuracy = 98.0;
        s1.consistency = 90.0;

        typr::SessionData s2 = s1;
        s2.mode = "words:25";
        s2.wpm = 75.0;

        auto id1 = repo->saveSession(s1);
        auto id2 = repo->saveSession(s2);
        assert(id1.has_value() && *id1 == 1);
        assert(id2.has_value() && *id2 == 2);

        std::vector<typr::KeyStat> ks = {
            {U'a', 10, 1, 100.0},
            {U'e', 20, 2, 180.0},
        };
        assert(repo->recordKeyStats(ks).has_value());
        assert(repo->recordKeyStats(ks).has_value());
    }

    // Inject a corrupt tail line in sessions.jsonl to verify tail-corruption resilience
    {
        std::ofstream out(tempDir / "sessions.jsonl", std::ios::app);
        out << "{\"id\":999,\"truncated\":\n";
    }

    // Reopen from disk and verify persistence + stats
    {
        auto repoRes = typr::openJsonRepository(tempDir.string());
        assert(repoRes.has_value());
        auto repo = *repoRes;

        auto count = repo->getCount();
        assert(count.has_value() && *count == 2);

        auto bestMode = repo->getBestWpmByMode("words:25");
        assert(bestMode.has_value() && bestMode->has_value());
        assert((*bestMode)->wpm == 75.0);

        auto keyStats = repo->getKeyStats();
        assert(keyStats.has_value() && keyStats->size() == 2);
        assert((*keyStats)[0].codepoint == U'a' && (*keyStats)[0].hits == 20);
        assert((*keyStats)[1].codepoint == U'e' && (*keyStats)[1].hits == 40);

        auto del = repo->deleteSession(1);
        assert(del.has_value() && *del);
        assert(*repo->getCount() == 1);
    }

    // Verify C ABI openJsonRepository
    TyprRepository* cRepo = typr_repo_open_json(tempDir.string().c_str());
    assert(cRepo != nullptr);
    assert(typr_repo_get_count(cRepo) == 1);
    typr_repo_destroy(cRepo);

    fs::remove_all(tempDir, ec);
}

int main() {
    testJsonContentPack();
    testJsonRepository();
    std::printf("typr_test_json: ALL PASSED\n");
    return 0;
}
