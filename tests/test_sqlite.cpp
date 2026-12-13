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

void testSqliteRepositoryCrudAndConcurrency() {
    const std::string dbPath = "typr_test_sessions.db";
    std::remove(dbPath.c_str());

    auto repoRes = typr::openSqliteRepository(dbPath);
    CHECK(repoRes.has_value());
    auto& repo = *repoRes;

    typr::SessionData s1{};
    s1.timestamp = "2026-01-01T12:00:00";
    s1.mode = "strict";
    s1.totalChars = 100;
    s1.correctChars = 95;
    s1.durationMs = 15000;
    s1.wpm = 76.0;
    s1.wpmRaw = 80.0;
    s1.accuracy = 95.0;

    auto id1 = repo->saveSession(s1);
    CHECK(id1.has_value() && *id1 > 0);

    auto loaded = repo->getSession(*id1);
    CHECK(loaded.has_value() && loaded->has_value());
    CHECK((*loaded)->mode == "strict");
    CHECK(std::fabs((*loaded)->wpm - 76.0) < 0.01);

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&repo, t]() {
            for (int i = 0; i < 10; ++i) {
                typr::SessionData d{};
                d.timestamp = "2026-01-01T12:01:00";
                d.mode = "flow";
                d.wpm = 60.0 + static_cast<double>(t * 5 + i);
                d.wpmRaw = d.wpm + 2.0;
                d.accuracy = 98.0;
                auto id = repo->saveSession(d);
                CHECK(id.has_value() && *id > 0);
            }
        });
    }
    for (auto& th : threads) th.join();

    auto count = repo->getCount();
    CHECK(count.has_value() && *count == 41);

    auto recent = repo->getRecent(5);
    CHECK(recent.has_value() && recent->size() == 5);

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
            "INSERT INTO typing_sentences (text_content, char_count, word_count, source_title, difficulty_category) "
            "VALUES ('Hello easy world.', 17, 3, 'Test', 'Easy');"
            "INSERT INTO typing_sentences (text_content, char_count, word_count, source_title, difficulty_category) "
            "VALUES ('Hard expert phrase.', 19, 3, 'Test', 'Expert');";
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
    sq.limit = 5;
    auto sp = *typr::makeSqliteContentProvider(sentDb, sq);
    auto chunk = sp->nextChunk();
    CHECK(chunk.has_value() && *chunk == "Hello easy world.");

    typr::ContentQuery wq{};
    wq.mode = typr::ContentMode::CommonWords;
    wq.minWordLength = 3;
    wq.maxWordLength = 6;
    wq.limit = 10;
    auto wp = *typr::makeSqliteContentProvider(wordDb, wq);
    auto words = wp->nextChunk();
    CHECK(words.has_value() && *words == "cat typing");

    std::remove(sentDb.c_str());
    std::remove(wordDb.c_str());
}

} // namespace

int main() {
    testSqliteRepositoryCrudAndConcurrency();
    testSqliteContentProviders();

    if (g_failed == 0) {
        std::printf("typr_test_sqlite: ALL PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "typr_test_sqlite: %d FAILED\n", g_failed);
    return 1;
}
