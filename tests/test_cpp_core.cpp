#include <typr.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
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

class FakeClock final : public typr::IClock {
public:
    explicit FakeClock(TimePoint start = TimePoint{}) : m_now(start) {}

    [[nodiscard]] TimePoint now() const noexcept override { return m_now; }

    void advance(std::chrono::milliseconds delta) noexcept { m_now += delta; }

private:
    TimePoint m_now;
};

class MultiChunkProvider final : public typr::IContentProvider {
public:
    explicit MultiChunkProvider(std::vector<std::string> chunks)
        : m_chunks(std::move(chunks)) {}

    [[nodiscard]] typr::Result<std::string> nextChunk() override {
        if (m_index >= m_chunks.size()) {
            return typr::makeError(typr::ErrorCode::EmptyContent, "exhausted");
        }
        return m_chunks[m_index++];
    }

    void reset() override { m_index = 0; }
    [[nodiscard]] bool isExhausted() const noexcept override { return m_index >= m_chunks.size(); }

private:
    std::vector<std::string> m_chunks;
    size_t m_index = 0;
};

void testUtf8() {
    const std::string sample = "caf\xC3\xA9 \xE2\x80\x94 \xF0\x9F\x9A\x80"; // "café — 🚀"
    const auto cps = typr::utf8::decodeAll(sample);
    CHECK(cps.size() == 8);
    CHECK(cps[3] == U'\u00E9'); // é
    CHECK(cps[5] == U'\u2014'); // —
    CHECK(cps[7] == U'\U0001F680'); // 🚀
    CHECK(typr::utf8::codepointCount(sample) == 8);

    std::string reencoded;
    for (char32_t cp : cps) {
        typr::utf8::appendCodepoint(cp, reencoded);
    }
    CHECK(reencoded == sample);
}

void testFormatChunk() {
    CHECK(typr::formatChunk("", 50).empty());
    CHECK(typr::formatChunk("hello world", 0).empty());
    CHECK(typr::formatChunk("  hello world  ", 50) == "hello world");
    CHECK(typr::formatChunk("First sentence. Second sentence.", 20) == "First sentence.");
    CHECK(typr::formatChunk("one two three four", 10) == "one two");
}

void testEngineStrictAndUtf8() {
    auto clock = std::make_shared<FakeClock>();
    auto provider = *typr::makeStringProvider("caf\xC3\xA9"); // "café"
    auto repo = typr::makeMemoryRepository();

    typr::EngineConfig cfg{};
    cfg.mode = typr::EngineMode::Strict;
    cfg.timerStart = typr::TimerStart::OnFirstKey;
    cfg.contentProvider = provider;
    cfg.autoSaveRepo = repo;
    cfg.autoSaveEnabled = true;
    cfg.clock = clock;

    auto engineRes = typr::Engine::create(std::move(cfg));
    CHECK(engineRes.has_value());
    auto& engine = *engineRes;

    int keyEvents = 0;
    bool finishedFired = false;
    auto handle = engine.onEvent([&](const typr::Event& ev) {
        if (std::holds_alternative<typr::KeystrokeEvent>(ev)) ++keyEvents;
        if (std::holds_alternative<typr::FinishedEvent>(ev)) finishedFired = true;
    });

    CHECK(engine.start().has_value());
    CHECK(engine.isRunning());

    // Timer must NOT advance before first keystroke when TimerStart::OnFirstKey
    clock->advance(std::chrono::seconds{10});
    CHECK(engine.stats().duration.count() == 0);

    engine.keyPress('c');
    clock->advance(std::chrono::seconds{30});
    engine.keyPress('x'); // wrong key in Strict mode: cursor stays at 'a'
    CHECK(engine.snapshotView().cursorIndex == 1);
    CHECK(engine.snapshotView().isIncorrectAt(1));

    engine.keyPress('a');
    engine.keyPress('f');
    engine.keyPressUtf8("\xC3\xA9"); // 'é'

    CHECK(engine.isCompleted());
    CHECK(finishedFired);
    CHECK(keyEvents == 5);
    CHECK(engine.stats().duration.count() == 30000);
    CHECK(engine.stats().correctKeystrokes == 4);
    CHECK(engine.stats().totalKeystrokes == 5);
    CHECK(std::fabs(engine.stats().accuracy - 80.0) < 0.01);

    // Auto-saved to MemoryRepository
    auto count = repo->getCount();
    CHECK(count.has_value() && *count == 1);
}

void testEngineFlowBackspaceAndTimeout() {
    auto clock = std::make_shared<FakeClock>();
    auto provider = *typr::makeStringProvider("abcdef");

    typr::EngineConfig cfg{};
    cfg.mode = typr::EngineMode::Flow;
    cfg.timeout = std::chrono::seconds{5};
    cfg.timerStart = typr::TimerStart::OnStart;
    cfg.contentProvider = provider;
    cfg.clock = clock;

    auto engine = *typr::Engine::create(std::move(cfg));
    bool timedOut = false;
    auto h = engine.onEvent([&](const typr::Event& ev) {
        if (std::holds_alternative<typr::TimeoutEvent>(ev)) timedOut = true;
    });

    CHECK(engine.start().has_value());
    engine.keyPress('a');
    engine.keyPress('z'); // wrong, advances cursor to 2
    CHECK(engine.snapshotView().cursorIndex == 2);
    CHECK(engine.snapshotView().isIncorrectAt(1));

    engine.backspacePress(); // erases error at index 1
    CHECK(engine.snapshotView().cursorIndex == 1);
    CHECK(!engine.snapshotView().isIncorrectAt(1));
    CHECK(engine.stats().incorrectKeystrokes == 0);

    // Pause freezes timer
    CHECK(engine.pause().has_value());
    clock->advance(std::chrono::seconds{10});
    CHECK(engine.resume().has_value());
    engine.tick();
    CHECK(engine.isRunning());
    CHECK(engine.stats().duration.count() == 0);

    // Advance past 5s timeout -> deterministic instant timeout!
    clock->advance(std::chrono::seconds{5});
    engine.tick();
    CHECK(engine.isTimedOut());
    CHECK(timedOut);
}

void testContinuousSegmentsAndWeakCallbackSafety() {
    auto clock = std::make_shared<FakeClock>();
    auto provider = std::make_shared<MultiChunkProvider>(std::vector<std::string>{"hi", "yo"});

    typr::CallbackHandle outlivedHandle;
    size_t segmentsCompleted = 0;

    {
        typr::EngineConfig cfg{};
        cfg.mode = typr::EngineMode::Strict;
        cfg.continuousSegments = true;
        cfg.contentProvider = provider;
        cfg.clock = clock;

        auto engine = *typr::Engine::create(std::move(cfg));
        outlivedHandle = engine.onEvent([&](const typr::Event& ev) {
            if (std::holds_alternative<typr::SegmentCompletedEvent>(ev)) {
                ++segmentsCompleted;
            }
        });

        CHECK(engine.start().has_value());
        engine.keyPress('h');
        engine.keyPress('i');
        // Should seamlessly advance to second chunk "yo"
        CHECK(engine.isRunning());
        CHECK(engine.snapshotView().text == "yo");
        CHECK(segmentsCompleted == 1);

        engine.keyPress('y');
        engine.keyPress('o');
        CHECK(engine.isCompleted());
        CHECK(segmentsCompleted == 2);
    }

    // Engine is destroyed; destroying outlivedHandle must be completely safe!
    CHECK(!static_cast<bool>(outlivedHandle));
    outlivedHandle.disconnect();
}

void testMemoryRepositoryConcurrency() {
    auto repo = typr::makeMemoryRepository();
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&repo, t]() {
            for (int i = 0; i < 25; ++i) {
                typr::SessionData d{};
                d.timestamp = "2026-01-01T00:00:00";
                d.mode = (t % 2 == 0) ? "strict" : "flow";
                d.wpm = 50.0 + static_cast<double>(t * 10 + i);
                d.wpmRaw = d.wpm + 5.0;
                d.accuracy = 95.0;
                auto saved = repo->saveSession(d);
                CHECK(saved.has_value() && *saved > 0);
            }
        });
    }
    for (auto& th : threads) th.join();

    auto count = repo->getCount();
    CHECK(count.has_value() && *count == 100);
    auto best = repo->getBestWpm();
    CHECK(best.has_value() && best->has_value() && (*best)->wpm == 104.0);
    auto strictRows = repo->getSessionsByMode("strict");
    CHECK(strictRows.has_value() && strictRows->size() == 50);
}

void testLoggerAndFileProvider() {
    const std::string logPath = "typr_test_log.txt";
    std::remove(logPath.c_str());

    auto logger = typr::Logger::create(typr::LogLevel::Warning, false);
    CHECK(logger->addFile(logPath).has_value());
    logger->log(typr::LogLevel::Info, "suppressed");
    logger->log(typr::LogLevel::Error, "visible error");
    logger.reset();

    std::ifstream in(logPath);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    std::remove(logPath.c_str());
    CHECK(content.find("suppressed") == std::string::npos);
    CHECK(content.find("visible error") != std::string::npos);

#ifndef TYPR_ENABLE_SQLITE
    auto sqlRes = typr::openSqliteRepository(":memory:");
    CHECK(!sqlRes.has_value() && sqlRes.error().code == typr::ErrorCode::Unsupported);
    auto sqlCp = typr::makeSqliteContentProvider("missing.db");
    CHECK(!sqlCp.has_value() && sqlCp.error().code == typr::ErrorCode::Unsupported);
#endif
}

} // namespace

int main() {
    testUtf8();
    testFormatChunk();
    testEngineStrictAndUtf8();
    testEngineFlowBackspaceAndTimeout();
    testContinuousSegmentsAndWeakCallbackSafety();
    testMemoryRepositoryConcurrency();
    testLoggerAndFileProvider();

    if (g_failed == 0) {
        std::printf("typr_test_cpp_core: ALL PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "typr_test_cpp_core: %d FAILED\n", g_failed);
    return 1;
}
