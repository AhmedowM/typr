#include <typr.hpp>

#include <sqlite3.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failed;                                                          \
        }                                                                        \
    } while (0)

void testSqliteRepositoryCrudAndMigration() {
    const std::string dbPath = "typr_test_sessions.db";
    std::remove(dbPath.c_str());

    // Pre-create a legacy v1 schema DB to verify idempotent migration
    {
        sqlite3* db = nullptr;
        CHECK(sqlite3_open(dbPath.c_str(), &db) == SQLITE_OK);
        const char* legacySql =
            "CREATE TABLE sessions ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  timestamp TEXT NOT NULL,"
            "  mode TEXT NOT NULL,"
            "  total_chars INTEGER NOT NULL,"
            "  correct_chars INTEGER NOT NULL,"
            "  duration_ms INTEGER NOT NULL,"
            "  wpm REAL NOT NULL,"
            "  wpm_raw REAL NOT NULL,"
            "  accuracy REAL NOT NULL"
            ");"
            "INSERT INTO sessions (timestamp, mode, total_chars, correct_chars, duration_ms, wpm, wpm_raw, accuracy) "
            "VALUES ('2025-12-01T10:00:00', 'strict', 100, 95, 15000, 76.0, 80.0, 95.0);";
        CHECK(sqlite3_exec(db, legacySql, nullptr, nullptr, nullptr) == SQLITE_OK);
        sqlite3_close(db);
    }

    auto repoRes = typr::openSqliteRepository(dbPath);
    CHECK(repoRes.has_value());
    auto& repo = *repoRes;

    // Legacy row should still load with default migrated fields
    auto legacyLoaded = repo->getSession(1);
    CHECK(legacyLoaded.has_value() && legacyLoaded->has_value());
    CHECK((*legacyLoaded)->mode == "strict");
    CHECK(std::fabs((*legacyLoaded)->consistency - 100.0) < 0.01);

    typr::SessionData s1{};
    s1.timestamp = "2026-01-01T12:00:00";
    s1.mode = "time:30";
    s1.correctChars = 95;
    s1.incorrectChars = 3;
    s1.extraChars = 1;
    s1.missedChars = 2;
    s1.durationMs = 30000;
    s1.wpm = 76.0;
    s1.wpmRaw = 80.0;
    s1.accuracy = 95.0;
    s1.consistency = 88.5;

    auto id1 = repo->saveSession(s1);
    CHECK(id1.has_value() && *id1 > 1);

    auto loaded = repo->getSession(*id1);
    CHECK(loaded.has_value() && loaded->has_value());
    CHECK((*loaded)->mode == "time:30");
    CHECK((*loaded)->correctChars == 95);
    CHECK((*loaded)->incorrectChars == 3);
    CHECK((*loaded)->extraChars == 1);
    CHECK((*loaded)->missedChars == 2);
    CHECK(std::fabs((*loaded)->consistency - 88.5) < 0.01);

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&repo, t]() {
            for (int i = 0; i < 10; ++i) {
                typr::SessionData d{};
                d.timestamp = "2026-01-01T12:01:00";
                d.mode = "words:25";
                d.correctChars = 100;
                d.wpm = 60.0 + static_cast<double>(t * 5 + i);
                d.wpmRaw = d.wpm + 2.0;
                d.accuracy = 98.0;
                d.consistency = 92.0;
                auto id = repo->saveSession(d);
                CHECK(id.has_value() && *id > 0);
            }
        });
    }
    for (auto& th : threads) th.join();

    auto count = repo->getCount();
    CHECK(count.has_value() && *count == 42);

    auto bestByMode = repo->getBestWpmByMode("time:30");
    CHECK(bestByMode.has_value() && bestByMode->has_value());
    CHECK(std::fabs((*bestByMode)->wpm - 76.0) < 0.01);

    // Key stats accumulation & clear
    std::vector<typr::KeyStat> ks = {
        typr::KeyStat{U'a', 10, 1, 900.0},
        typr::KeyStat{U'z', 5, 3, 1200.0},
    };
    CHECK(repo->recordKeyStats(ks).has_value());
    CHECK(repo->recordKeyStats(ks).has_value());
    auto loadedKs = *repo->getKeyStats();
    CHECK(loadedKs.size() == 2);
    CHECK(loadedKs[0].codepoint == U'a' && loadedKs[0].hits == 20 && loadedKs[0].misses == 2);
    CHECK(loadedKs[1].codepoint == U'z' && loadedKs[1].hits == 10 && loadedKs[1].misses == 6);
    CHECK(repo->clearKeyStats().has_value());
    CHECK((*repo->getKeyStats()).empty());

    auto deleted = repo->deleteSession(*id1);
    CHECK(deleted.has_value() && *deleted == true);

    auto clearRes = repo->clearAll();
    CHECK(clearRes.has_value());
    CHECK(*repo->getCount() == 0);

    repo.reset();
    std::remove(dbPath.c_str());
}

void testSqliteContentProviders() {
    const std::string sentDb = "typr_test_sentences.db";
    const std::string wordDb = "typr_test_words.db";
    std::remove(sentDb.c_str());
    std::remove(wordDb.c_str());

    {
        sqlite3* db = nullptr;
        CHECK(sqlite3_open(sentDb.c_str(), &db) == SQLITE_OK);
        const char* sql =
            "CREATE TABLE typing_sentences ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  text_content TEXT NOT NULL,"
            "  char_count INTEGER NOT NULL,"
            "  word_count INTEGER NOT NULL,"
            "  source_title TEXT NOT NULL,"
            "  source_author TEXT DEFAULT 'Unknown',"
            "  difficulty_category TEXT DEFAULT 'Normal'"
            ");"
            "INSERT INTO typing_sentences (text_content, char_count, word_count, source_title, source_author, difficulty_category) "
            "VALUES ('Hello easy world.', 17, 3, 'Test Book', 'Jane Doe', 'Easy');"
            "INSERT INTO typing_sentences (text_content, char_count, word_count, source_title, source_author, difficulty_category) "
            "VALUES ('Hard expert phrase.', 19, 3, 'Hard Book', 'John Doe', 'Expert');";
        CHECK(sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK);
        sqlite3_close(db);
    }

    {
        sqlite3* db = nullptr;
        CHECK(sqlite3_open(wordDb.c_str(), &db) == SQLITE_OK);
        const char* sql =
            "CREATE TABLE words ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  word TEXT NOT NULL UNIQUE,"
            "  word_length INTEGER NOT NULL,"
            "  frequency_rank INTEGER NOT NULL,"
            "  difficulty_rating REAL DEFAULT 1.0"
            ");"
            "INSERT INTO words (word, word_length, frequency_rank) VALUES ('cat', 3, 1);"
            "INSERT INTO words (word, word_length, frequency_rank) VALUES ('typing', 6, 2);"
            "INSERT INTO words (word, word_length, frequency_rank) VALUES ('extraordinary', 13, 3);";
        CHECK(sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK);
        sqlite3_close(db);
    }

    typr::ContentQuery sq{};
    sq.mode = typr::ContentMode::Sentences;
    sq.difficulty = "Easy";
    sq.limit = 1;
    auto sp = *typr::makeSqliteContentProvider(sentDb, sq);
    auto chunk = sp->nextChunk();
    CHECK(chunk.has_value());
    CHECK(chunk->text == "Hello easy world.");
    CHECK(chunk->quote.has_value());
    CHECK(chunk->quote->source == "Test Book");
    CHECK(chunk->quote->author == "Jane Doe");

    typr::ContentQuery wq{};
    wq.mode = typr::ContentMode::CommonWords;
    wq.minWordLength = 3;
    wq.maxWordLength = 6;
    wq.limit = 10;
    auto wp = *typr::makeSqliteContentProvider(wordDb, wq);
    auto words = wp->nextChunk();
    CHECK(words.has_value() && words->text == "cat typing");

    std::remove(sentDb.c_str());
    std::remove(wordDb.c_str());
}

} // namespace

int main() {
    testSqliteRepositoryCrudAndMigration();
    testSqliteContentProviders();

    if (g_failed == 0) {
        std::printf("typr_test_sqlite: ALL PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "typr_test_sqlite: %d FAILED\n", g_failed);
    return 1;
}
