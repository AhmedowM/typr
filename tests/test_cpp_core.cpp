#include <typr.hpp>
#include "text_pipeline.hpp"
#include "utf8.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <variant>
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
    void advance(std::chrono::milliseconds ms) noexcept { m_now += ms; }

private:
    TimePoint m_now;
};

void typeString(typr::Engine& engine, std::string_view text, FakeClock* clock = nullptr, int msPerKey = 0) {
    size_t offset = 0;
    while (offset < text.size()) {
        const char32_t cp = typr::utf8::decodeNext(text, offset);
        engine.keyPress(cp);
        if (clock && msPerKey > 0) {
            clock->advance(std::chrono::milliseconds{msPerKey});
        }
    }
}

void testTextPipelineAndGenerator() {
    const std::string raw = "  \t\u201CHello\u201D \u2014  world\u2026\n\r\t it\u2019s  ok \x07 ";
    const std::string norm = typr::detail::normalizeText(raw);
    CHECK(norm == "\"Hello\" - world... it's ok");

    const auto tokens = typr::detail::tokenizeWords(raw);
    CHECK(tokens.size() == 5);
    CHECK(tokens[0] == "\"Hello\"");
    CHECK(tokens[1] == "-");
    CHECK(tokens[2] == "world...");
    CHECK(tokens[3] == "it's");
    CHECK(tokens[4] == "ok");

    std::vector<std::string> base = {"the", "quick", "brown", "fox", "jumps", "over", "lazy", "dog"};
    typr::detail::WordGenerator gen1(typr::TextModifiers{true, true, 42});
    typr::detail::WordGenerator gen2(typr::TextModifiers{true, true, 42});
    const auto out1 = gen1.transform(base);
    const auto out2 = gen2.transform(base);
    CHECK(out1 == out2);
    CHECK(!out1.empty());
    CHECK(out1[0][0] >= 'A' && out1[0][0] <= 'Z');
}

void testWordsModeExtraMissedAndBackspace() {
    auto clock = std::make_shared<FakeClock>();
    auto provider = *typr::makeStringProvider("cat dog bird");

    typr::EngineConfig cfg{};
    cfg.testMode = typr::TestMode::words(3);
    cfg.stopOnError = typr::StopOnError::Off;
    cfg.confidenceMode = typr::ConfidenceMode::Off;
    cfg.contentProvider = provider;
    cfg.clock = clock;

    auto engine = *typr::Engine::create(std::move(cfg));
    CHECK(engine.state() == typr::EngineState::Idle);

    CHECK(engine.start().has_value());
    CHECK(engine.state() == typr::EngineState::Ready);

    // Space while Ready does not start the timer
    engine.keyPress(' ');
    CHECK(engine.state() == typr::EngineState::Ready);

    // Word 0 ("cat"): type "caxz" (2 correct, 1 incorrect, 1 extra), then Space
    typeString(engine, "caxz", clock.get(), 100);
    CHECK(engine.state() == typr::EngineState::Running);
    {
        auto snap = engine.snapshotView();
        CHECK(snap.words[0].charStateAt(0) == typr::CharState::Correct);
        CHECK(snap.words[0].charStateAt(1) == typr::CharState::Correct);
        CHECK(snap.words[0].charStateAt(2) == typr::CharState::Incorrect);
        CHECK(snap.words[0].charStateAt(3) == typr::CharState::Extra);
    }
    engine.keyPress(' ');

    // Backspace from start of Word 1 returns to erroneous Word 0
    engine.backspacePress();
    CHECK(engine.snapshotView().activeWordIndex == 0);
    // Erase 'z' and 'x', retype 't' so Word 0 is now correct
    engine.backspacePress();
    engine.backspacePress();
    engine.keyPress('t');
    engine.keyPress(' ');
    CHECK(engine.snapshotView().activeWordIndex == 1);
    CHECK(engine.snapshotView().words[0].isCorrect());

    // Backspace from start of Word 1 must NOT jump back into already-correct Word 0
    engine.backspacePress();
    CHECK(engine.snapshotView().activeWordIndex == 1);

    // Word 1 ("dog"): type "d" then Space -> 'o' and 'g' become Missed
    engine.keyPress('d');
    engine.keyPress(' ');
    {
        auto snap = engine.snapshotView();
        CHECK(snap.activeWordIndex == 2);
        CHECK(snap.words[1].charStateAt(0) == typr::CharState::Correct);
        CHECK(snap.words[1].charStateAt(1) == typr::CharState::Missed);
        CHECK(snap.words[1].charStateAt(2) == typr::CharState::Missed);
    }

    // Word 2 ("bird"): type wrong prefix, test backspaceWord(), then finish
    typeString(engine, "xyz", clock.get(), 100);
    engine.backspaceWord();
    CHECK(engine.snapshotView().activeCharIndex == 0);
    typeString(engine, "bird", clock.get(), 100);

    // Auto-finishes on final word without needing trailing Space
    CHECK(engine.state() == typr::EngineState::Finished);
    CHECK(engine.finishReason() == typr::FinishReason::Completed);

    const auto stats = engine.stats();
    CHECK(stats.chars.correct > 0);
    CHECK(stats.chars.missed == 2);
    CHECK(!stats.keyStats.empty());
}

void testStopOnErrorAndConfidencePolicies() {
    auto clock = std::make_shared<FakeClock>();
    auto provider = *typr::makeStringProvider("ab cd");

    // StopOnError::Letter blocks caret advancement on mistakes
    {
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::words(2);
        cfg.stopOnError = typr::StopOnError::Letter;
        cfg.contentProvider = provider;
        cfg.clock = clock;

        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        engine.keyPress('z'); // wrong
        CHECK(engine.snapshotView().activeCharIndex == 0);
        engine.keyPress('a');
        CHECK(engine.snapshotView().activeCharIndex == 1);
    }

    // StopOnError::Word blocks Space until current word is correct
    {
        provider->reset();
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::words(2);
        cfg.stopOnError = typr::StopOnError::Word;
        cfg.confidenceMode = typr::ConfidenceMode::On;
        cfg.contentProvider = provider;
        cfg.clock = clock;

        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        engine.keyPress('a');
        engine.keyPress('x');
        engine.keyPress(' '); // blocked!
        CHECK(engine.snapshotView().activeWordIndex == 0);
        engine.backspacePress();
        engine.keyPress('b');
        engine.keyPress(' ');
        CHECK(engine.snapshotView().activeWordIndex == 1);
    }

    // ConfidenceMode::Max disables backspace completely
    {
        provider->reset();
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::words(2);
        cfg.confidenceMode = typr::ConfidenceMode::Max;
        cfg.contentProvider = provider;
        cfg.clock = clock;

        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        engine.keyPress('a');
        engine.backspacePress();
        engine.backspaceWord();
        CHECK(engine.snapshotView().activeCharIndex == 1);
    }
}

void testTimeModeTimelinePauseAndAutoSave() {
    auto clock = std::make_shared<FakeClock>();
    auto provider = *typr::makeStringProvider("one two three four five");
    auto repo = typr::makeMemoryRepository();

    typr::EngineConfig cfg{};
    cfg.testMode = typr::TestMode::time(std::chrono::seconds{3});
    cfg.contentProvider = provider;
    cfg.autoSaveRepo = repo;
    cfg.autoSaveEnabled = true;
    cfg.clock = clock;

    auto engine = *typr::Engine::create(std::move(cfg));

    bool gotFinished = false;
    typr::FinishReason reason = typr::FinishReason::None;
    auto handle = engine.onEvent([&](const typr::Event& ev) {
        if (const auto* f = std::get_if<typr::FinishedEvent>(&ev)) {
            gotFinished = true;
            reason = f->reason;
        }
    });

    CHECK(engine.start().has_value());
    engine.keyPress('o');
    clock->advance(std::chrono::milliseconds{1000});
    engine.tick();
    engine.keyPress('n');
    engine.keyPress('e');
    engine.keyPress(' ');

    // Pause for 5 seconds — must not count toward timeout
    CHECK(engine.pause().has_value());
    CHECK(engine.state() == typr::EngineState::Paused);
    clock->advance(std::chrono::milliseconds{5000});
    engine.tick();
    CHECK(engine.state() == typr::EngineState::Paused);

    CHECK(engine.resume().has_value());
    clock->advance(std::chrono::milliseconds{1000});
    engine.tick();
    CHECK(engine.state() == typr::EngineState::Running);
    CHECK(engine.remainingTime() == std::chrono::milliseconds{1000});

    clock->advance(std::chrono::milliseconds{1000});
    engine.tick();
    CHECK(engine.state() == typr::EngineState::Finished);
    CHECK(engine.finishReason() == typr::FinishReason::TimedOut);
    CHECK(gotFinished && reason == typr::FinishReason::TimedOut);

    const auto stats = engine.stats();
    CHECK(stats.timeline.size() >= 3);
    CHECK(stats.consistency >= 0.0 && stats.consistency <= 100.0);

    // Auto-save persisted 1 session
    CHECK(*repo->getCount() == 1);
    auto all = *repo->getAll();
    CHECK(all[0].mode == "time:3");
}

void testQuoteAndZenModesAndWeakHandle() {
    // Quote mode with metadata
    {
        auto provider = *typr::makeStringProvider(
            "Stay hungry.",
            typr::QuoteMeta{"Stanford Speech", "Steve Jobs"});
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::quote();
        cfg.contentProvider = provider;

        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        auto snap = engine.snapshot();
        CHECK(snap.quote.has_value());
        CHECK(snap.quote->author == "Steve Jobs");
        CHECK(snap.quote->source == "Stanford Speech");
    }

    // Zen mode (no provider needed) + CallbackHandle outliving Engine
    typr::CallbackHandle danglingHandle;
    {
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::zen();
        auto engine = *typr::Engine::create(std::move(cfg));
        danglingHandle = engine.onEvent([](const typr::Event&) {});
        CHECK(static_cast<bool>(danglingHandle));

        CHECK(engine.start().has_value());
        typeString(engine, "free typing ");
        CHECK(engine.snapshotView().words.size() == 3);
        CHECK(engine.stop().has_value());
        CHECK(engine.state() == typr::EngineState::Finished);
        CHECK(engine.finishReason() == typr::FinishReason::Stopped);
    }
    CHECK(!static_cast<bool>(danglingHandle));
    danglingHandle.disconnect(); // Safe no-op
}

void testSessionRulesWeakKeysAndRepoKeyStats() {
    auto clock = std::make_shared<FakeClock>();
    auto repo = typr::makeMemoryRepository();

    // 1. Sudden death fails on first wrong char and does NOT auto-save
    {
        auto provider = *typr::makeStringProvider("hello world");
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::words(2);
        cfg.rules.suddenDeath = true;
        cfg.contentProvider = provider;
        cfg.autoSaveRepo = repo;
        cfg.autoSaveEnabled = true;
        cfg.clock = clock;

        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        engine.keyPress('h');
        engine.keyPress('x'); // wrong -> sudden death!
        CHECK(engine.state() == typr::EngineState::Finished);
        CHECK(engine.finishReason() == typr::FinishReason::Failed);
        CHECK(*repo->getCount() == 0);
    }

    // 2. minWpm fails after 3s grace period
    {
        auto provider = *typr::makeStringProvider("hello world");
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::words(2);
        cfg.rules.minWpm = 100.0;
        cfg.contentProvider = provider;
        cfg.clock = clock;

        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        engine.keyPress('h');
        clock->advance(std::chrono::milliseconds{3500});
        engine.tick();
        CHECK(engine.state() == typr::EngineState::Finished);
        CHECK(engine.finishReason() == typr::FinishReason::Failed);
    }

    // 3. WeakKeyProvider prioritizes words containing target keys
    {
        auto base = *typr::makeStringProvider("cat dog zebra quiz apple");
        auto weak = *typr::makeWeakKeyProvider(base, {U'z', U'q'});
        auto chunk = weak->nextChunk();
        CHECK(chunk.has_value());
        const auto tokens = typr::detail::tokenizeWords(chunk->text);
        CHECK(tokens.size() >= 2);
        CHECK(tokens[0] == "zebra" && tokens[1] == "quiz");
    }

    // 4. Guarded structural mutators & restart()
    {
        auto provider = *typr::makeStringProvider("one two");
        typr::EngineConfig cfg{};
        cfg.testMode = typr::TestMode::words(2);
        cfg.contentProvider = provider;
        auto engine = *typr::Engine::create(std::move(cfg));
        CHECK(engine.start().has_value());
        engine.keyPress('o'); // Ready -> Running
        auto err1 = engine.setTestMode(typr::TestMode::zen());
        CHECK(!err1.has_value() && err1.error().code == typr::ErrorCode::AlreadyRunning);
        auto err2 = engine.setModifiers(typr::TextModifiers{true, false, 1});
        CHECK(!err2.has_value() && err2.error().code == typr::ErrorCode::AlreadyRunning);
        CHECK(engine.restart().has_value());
        CHECK(engine.state() == typr::EngineState::Ready);
        CHECK(engine.setTestMode(typr::TestMode::zen()).has_value());
    }

    // 5. Repository key_stats & getBestWpmByMode
    {
        std::vector<typr::KeyStat> ks = {
            typr::KeyStat{U'p', 8, 2, 1200.0},
            typr::KeyStat{U'e', 20, 0, 1600.0},
        };
        CHECK(repo->recordKeyStats(ks).has_value());
        CHECK(repo->recordKeyStats(ks).has_value()); // accumulates!
        auto loaded = *repo->getKeyStats();
        CHECK(loaded.size() == 2);
        CHECK(loaded[0].codepoint == U'e' && loaded[0].hits == 40);
        CHECK(loaded[1].codepoint == U'p' && loaded[1].hits == 16 && loaded[1].misses == 4);

        typr::SessionData s1{};
        s1.mode = "time:30"; s1.wpm = 80.0;
        typr::SessionData s2{};
        s2.mode = "time:30"; s2.wpm = 95.0;
        CHECK(repo->saveSession(s1).has_value());
        CHECK(repo->saveSession(s2).has_value());
        auto best = *repo->getBestWpmByMode("time:30");
        CHECK(best.has_value() && std::fabs(best->wpm - 95.0) < 0.01);
        CHECK(!(*repo->getBestWpmByMode("words:50")).has_value());
    }
}

} // namespace

int main() {
    testTextPipelineAndGenerator();
    testWordsModeExtraMissedAndBackspace();
    testStopOnErrorAndConfidencePolicies();
    testTimeModeTimelinePauseAndAutoSave();
    testQuoteAndZenModesAndWeakHandle();
    testSessionRulesWeakKeysAndRepoKeyStats();

    if (g_failed == 0) {
        std::printf("typr_test_cpp_core: ALL PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "typr_test_cpp_core: %d FAILED\n", g_failed);
    return 1;
}
