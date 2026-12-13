#include <typrpp.hpp>

#include <typr/version.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

#if defined(_WIN32) && defined(_DEBUG)
#include <crtdbg.h>
#include <stdlib.h>

void suppress_msvc_popups() {
    // Direct CRT assertion failure output to stderr instead of a GUI message box
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);

    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);

    // Disable CRT error dialogs (assert, abort, invalid parameter)
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

    // Suppress invalid parameter handler dialog (e.g. NULL pointer checks in Debug CRT)
    _set_invalid_parameter_handler([](const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {});
}
#endif

static int tests_passed = 0;
static int tests_failed = 0;
static int test_count = 0;

#define TEST(name) do { \
    test_count++; \
    fprintf(stderr, "  TEST %d: %s ... ", test_count, name); \
    fflush(stderr); \
} while(0)

#define PASS() do { \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define FAIL(msg) do { \
    tests_failed++; \
    printf("FAILED: %s (line %d)\n", msg, __LINE__); \
} while(0)

#define ASSERT(cond, msg) do { \
    if (!(cond)) { FAIL(msg); return; } \
} while(0)

static typrpp::ContentProvider& getSharedContent() {
    static typrpp::ContentProvider p = typrpp::ContentProvider::fromString("The end!!!");
    return p;
}

static typrpp::Engine makeEngine(typrpp::EngineMode mode, uint16_t timeout = 0) {
    auto& sharedContent = getSharedContent();
    sharedContent.reset();
    return typrpp::Engine(mode, sharedContent, timeout);
}

// ===== Creation & Config =====

static void test_create_destroy() {
    TEST("Engine creation and destruction");
    auto e = makeEngine(typrpp::EngineMode::Strict, 0);
    ASSERT(e.mode() == typrpp::EngineMode::Strict, "mode should be Strict");
    ASSERT(e.timeout() == 0, "timeout should be 0");
    ASSERT(e.isIdle(), "engine should be idle after creation");
    PASS();
}

static void test_mode() {
    TEST("Mode get/set");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    ASSERT(e.mode() == typrpp::EngineMode::Strict, "initial mode should be Strict");
    e.setMode(typrpp::EngineMode::Flow);
    ASSERT(e.mode() == typrpp::EngineMode::Flow, "mode should be Flow after set");
    e.setMode(typrpp::EngineMode::Strict);
    ASSERT(e.mode() == typrpp::EngineMode::Strict, "mode should be Strict after set back");
    PASS();
}

static void test_timeout() {
    TEST("Timeout get/set");
    auto e = makeEngine(typrpp::EngineMode::Strict, 30);
    ASSERT(e.timeout() == 30, "initial timeout should be 30");
    e.setTimeout(60);
    ASSERT(e.timeout() == 60, "timeout should be 60 after set");
    PASS();
}

// ===== State Transitions =====

static void test_state_transitions() {
    TEST("State transitions: start -> stop");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    ASSERT(e.isIdle(), "should be idle initially");
    e.start();
    ASSERT(e.isRunning(), "should be running after start");
    ASSERT(!e.isIdle(), "should not be idle after start");
    e.stop();
    ASSERT(!e.isIdle(), "should not be idle (has stop cause)");
    ASSERT(e.isStopped(), "should be stopped (user stop)");
    PASS();
}

static void test_pause_resume() {
    TEST("State transitions: start -> pause -> resume -> stop");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    ASSERT(e.isRunning(), "should be running after start");
    e.pause();
    ASSERT(e.isPaused(), "should be paused after pause");
    ASSERT(!e.isRunning(), "should not be running after pause");
    e.resume();
    ASSERT(e.isRunning(), "should be running after resume");
    e.stop();
    ASSERT(e.isStopped(), "should be stopped");
    PASS();
}

static void test_reset() {
    TEST("State transitions: start -> reset");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    ASSERT(e.isRunning(), "should be running after start");
    e.reset();
    ASSERT(e.isIdle(), "should be idle after reset");
    ASSERT(!e.isStopped(), "should not be stopped after reset");
    ASSERT(!e.isCompleted(), "should not be completed after reset");
    PASS();
}

// ===== Strict Mode =====

static void test_strict_correct_key() {
    TEST("Strict mode: correct key advances");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    ASSERT(e.isRunning(), "should be running");
    e.keyPress('T');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should be 1");
    ASSERT(fabs(stats.accuracy - 100.0) < 0.001, "accuracy should be ~100%");
    PASS();
}

static void test_strict_incorrect_key() {
    TEST("Strict mode: incorrect key does not advance");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    e.keyPress('X');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1");
    ASSERT(stats.correctKeystrokes == 0, "correctKeystrokes should be 0");
    ASSERT(stats.accuracy == 0.0, "accuracy should be 0%");
    e.keyPress('T');
    stats = e.stats();
    ASSERT(stats.totalKeystrokes == 2, "totalKeystrokes should be 2");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should be 1");
    PASS();
}

static void test_strict_backspace_disabled() {
    TEST("Strict mode: backspace is disabled");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    e.keyPress('T');
    e.backspacePress();
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should still be 1");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should still be 1");
    PASS();
}

// ===== Flow Mode =====

static void test_flow_correct_key() {
    TEST("Flow mode: correct key advances");
    auto e = makeEngine(typrpp::EngineMode::Flow);
    e.start();
    e.keyPress('T');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should be 1");
    PASS();
}

static void test_flow_incorrect_key_advances() {
    TEST("Flow mode: incorrect key still advances");
    auto e = makeEngine(typrpp::EngineMode::Flow);
    e.start();
    e.keyPress('X');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1");
    ASSERT(stats.correctKeystrokes == 0, "correctKeystrokes should be 0");
    e.keyPress('h');
    stats = e.stats();
    ASSERT(stats.totalKeystrokes == 2, "totalKeystrokes should be 2");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should be 1");
    PASS();
}

static void test_flow_backspace_correct() {
    TEST("Flow mode: backspace over correct key");
    auto e = makeEngine(typrpp::EngineMode::Flow);
    e.start();
    e.keyPress('T');
    e.keyPress('h');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 2, "totalKeystrokes should be 2");
    ASSERT(stats.correctKeystrokes == 2, "correctKeystrokes should be 2");
    e.backspacePress();
    stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1 after undoing a keystroke");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should be 1 after undoing correct char");
    PASS();
}

static void test_flow_backspace_incorrect() {
    TEST("Flow mode: backspace over incorrect key");
    auto e = makeEngine(typrpp::EngineMode::Flow);
    e.start();
    e.keyPress('X');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1");
    ASSERT(stats.incorrectKeystrokes == 1, "incorrectKeystrokes should be 1");
    e.backspacePress();
    stats = e.stats();
    ASSERT(stats.totalKeystrokes == 0, "totalKeystrokes should be 0 after undoing the only keystroke");
    ASSERT(stats.incorrectKeystrokes == 0, "incorrectKeystrokes should be 0 after undoing incorrect key");
    e.keyPress('T');
    stats = e.stats();
    ASSERT(stats.totalKeystrokes == 1, "totalKeystrokes should be 1");
    ASSERT(stats.correctKeystrokes == 1, "correctKeystrokes should be 1");
    PASS();
}

static void test_flow_backspace_at_start() {
    TEST("Flow mode: backspace at start does not crash");
    auto content = typrpp::ContentProvider::fromString("a");
    typrpp::Engine e(typrpp::EngineMode::Flow, content, 0);
    e.start();
    e.backspacePress();
    ASSERT(!e.isError(), "backspace at position 0 should not cause error");
    e.keyPress('a');
    ASSERT(e.isCompleted(), "completing 'a' should finish session");
    PASS();
}

// ===== Session Completion =====

static void test_session_complete_strict() {
    TEST("Strict mode: session completion");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    bool finished = false, stopped = false;
    auto h1 = e.onFinished([&] { finished = true; });
    auto h2 = e.onStopped([&] { stopped = true; });
    e.start();
    std::string_view text = "The end!!!";
    for (char c : text) { e.keyPress(c); }
    ASSERT(!e.isIdle(), "should not be idle (has finish cause)");
    ASSERT(e.isCompleted(), "should be completed");
    ASSERT(finished, "Finished callback should have fired");
    ASSERT(stopped, "Stopped callback should have fired");
    PASS();
}

static void test_session_complete_flow() {
    TEST("Flow mode: session completion");
    auto e = makeEngine(typrpp::EngineMode::Flow);
    bool finished = false, stopped = false;
    auto h1 = e.onFinished([&] { finished = true; });
    auto h2 = e.onStopped([&] { stopped = true; });
    e.start();
    std::string_view text = "The end!!!";
    for (char c : text) { e.keyPress(c); }
    ASSERT(!e.isIdle(), "should not be idle (has finish cause)");
    ASSERT(e.isCompleted(), "should be completed");
    ASSERT(finished, "Finished callback should have fired");
    ASSERT(stopped, "Stopped callback should have fired");
    PASS();
}

// ===== Callbacks =====

static void test_callbacks() {
    TEST("Callback system: all lifecycle events fire");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    bool started = false, stopped = false, paused = false, resumed = false;
    bool correct = false, incorrect = false, backspace = false;
    auto h1 = e.onStarted([&] { started = true; });
    auto h2 = e.onStopped([&] { stopped = true; });
    auto h3 = e.onPaused([&] { paused = true; });
    auto h4 = e.onResumed([&] { resumed = true; });
    auto h5 = e.onCorrectKeystroke([&] { correct = true; });
    auto h6 = e.onIncorrectKeystroke([&] { incorrect = true; });
    auto h7 = e.onBackspace([&] { backspace = true; });

    e.start();
    ASSERT(started, "Started callback should fire");

    e.keyPress('T');
    ASSERT(correct, "CorrectKeystroke callback should fire");

    e.keyPress('X');
    ASSERT(incorrect, "IncorrectKeystroke callback should fire");

    e.pause();
    ASSERT(paused, "Paused callback should fire");

    e.resume();
    ASSERT(resumed, "Resumed callback should fire");

    e.stop();
    ASSERT(stopped, "Stopped callback should fire");
    PASS();
}

static void test_multiple_callbacks() {
    TEST("Multiple callbacks for same event");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    int c1 = 0, c2 = 0;
    auto h1 = e.onStarted([&] { c1++; });
    auto h2 = e.onStarted([&] { c2++; });
    e.start();
    ASSERT(c1 == 1, "first callback should fire once");
    ASSERT(c2 == 1, "second callback should fire once");
    PASS();
}

static void test_signal_disconnect() {
    TEST("Signal: disconnect removes callback");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    int count = 0;
    typrpp::CallbackHandle handle;
    {
        auto h = e.onStarted([&] { count++; });
        handle = std::move(h);
    }
    handle.disconnect();
    e.start();
    ASSERT(count == 0, "callback should NOT fire after disconnect");
    PASS();
}

static void test_callback_raii() {
    TEST("CallbackHandle: RAII disconnect on destruction");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    int count = 0;
    {
        auto h = e.onStarted([&] { count++; });
        ASSERT(h, "handle should be valid");
    }
    e.start();
    ASSERT(count == 0, "callback should NOT fire after handle destruction");
    PASS();
}

static void test_callback_move() {
    TEST("CallbackHandle: move semantics");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    int count = 0;
    auto h1 = e.onStarted([&] { count++; });
    auto h2 = std::move(h1);
    ASSERT(h2, "moved-to handle should be valid");
    ASSERT(!h1, "moved-from handle should be invalid");
    e.start();
    ASSERT(count == 1, "callback should fire via moved handle");
    PASS();
}

// ===== Stats =====

static void test_stats_accuracy() {
    TEST("Stats: accuracy calculation");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    e.keyPress('T');
    e.keyPress('X');
    e.keyPress('h');
    e.keyPress('e');
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 4, "totalKeystrokes should be 4");
    ASSERT(stats.correctKeystrokes == 3, "correctKeystrokes should be 3");
    ASSERT(stats.accuracy == 75.0, "accuracy should be 75.0");
    PASS();
}

static void test_stats_before_start() {
    TEST("Stats: get stats before starting");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 0, "totalKeystrokes should be 0");
    ASSERT(stats.correctKeystrokes == 0, "correctKeystrokes should be 0");
    ASSERT(stats.wpm == 0.0, "wpm should be 0.0");
    ASSERT(stats.wpmRaw == 0.0, "wpmRaw should be 0.0");
    ASSERT(stats.durationMs.count() == 0, "durationMs should be 0");
    PASS();
}

// ===== Error / Edge Cases =====

static void test_error_already_running() {
    TEST("Error handling: start when already running does not crash");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    e.start(); // should not crash
    PASS();
}

static void test_error_not_running() {
    TEST("Error handling: stop when not running does not crash");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.stop(); // should not crash
    PASS();
}

static void test_ctypr_error() {
    TEST("Error: Error produces correct what() string");
    try {
        throw typrpp::Error(typrpp::ErrorCode::AlreadyRunning);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "Already Running") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::None);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "No Error") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::InvalidMode);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "Invalid Mode") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::InvalidTimeout);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "Invalid Timeout") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::Content);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "Content Error") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::Config);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "Config Error") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::File);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "File Error") == 0, "error string should match");
    }
    try {
        throw typrpp::Error(typrpp::ErrorCode::Unknown);
    } catch (const typrpp::Error& e) {
        ASSERT(strcmp(e.what(), "Unknown Error") == 0, "error string should match");
    }
    PASS();
}

static void test_error_what_non_empty() {
    TEST("Error: what() is non-empty for all ErrorCodes");
    const typrpp::ErrorCode codes[] = {
        typrpp::ErrorCode::None, typrpp::ErrorCode::InvalidMode, typrpp::ErrorCode::InvalidTimeout,
        typrpp::ErrorCode::AlreadyRunning, typrpp::ErrorCode::NotRunning, typrpp::ErrorCode::Config,
        typrpp::ErrorCode::Content, typrpp::ErrorCode::State, typrpp::ErrorCode::Provider,
        typrpp::ErrorCode::File, typrpp::ErrorCode::Unknown
    };
    for (auto c : codes) {
        typrpp::Error err(c);
        ASSERT(strlen(err.what()) > 0, "Error::what() should not be empty");
    }
    PASS();
}

static void test_pause_error_path() {
    TEST("Error handling: pause when not running");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    ASSERT(e.isIdle(), "should be idle");
    e.pause();
    ASSERT(e.isIdle(), "should still be idle after pause on non-running engine");
    PASS();
}

static void test_resume_error_path() {
    TEST("Error handling: resume when not paused");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    ASSERT(e.isRunning(), "should be running");
    e.resume();
    ASSERT(e.isRunning(), "should still be running after resume on non-paused engine");
    e.stop();
    PASS();
}

// ===== Timeout =====

static void test_timeout_zero_disabled() {
    TEST("Timeout: zero timeout means no timeout");
    auto e = makeEngine(typrpp::EngineMode::Strict, 0);
    e.start();
    e.keyPress('T');
    e.keyPress('h');
    e.keyPress('e');
    ASSERT(e.isRunning(), "should still be running (no timeout)");
    e.stop();
    PASS();
}

static void test_timeout_triggers() {
    TEST("Timeout: triggers after configured duration");
    auto e = makeEngine(typrpp::EngineMode::Strict, 1);
    bool timedOut = false;
    auto h = e.onTimeout([&] { timedOut = true; });
    e.start();
    ASSERT(e.isRunning(), "should be running");
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    e.keyPress('T');
    ASSERT(e.isTimedOut(), "should be timed out");
    ASSERT(timedOut, "Timeout callback should have fired");
    auto stats = e.stats();
    ASSERT(stats.totalKeystrokes == 0, "key should not have been processed after timeout");
    PASS();
}

static void test_timeout_pause_does_not_accumulate() {
    TEST("Timeout: paused time does not count toward timeout");
    auto e = makeEngine(typrpp::EngineMode::Strict, 1);
    e.start();
    e.keyPress('T');
    e.pause();
    ASSERT(e.isPaused(), "should be paused");
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    e.resume();
    ASSERT(e.isRunning(), "should still be running (paused time not counted)");
    e.keyPress('h');
    ASSERT(e.isRunning(), "should still be running after resume + key");
    e.stop();
    PASS();
}

static void test_tick() {
    TEST("Tick: updates timer and can trigger timeout");
    auto e = makeEngine(typrpp::EngineMode::Strict, 1);
    e.start();
    ASSERT(e.isRunning(), "should be running");
    e.tick();
    ASSERT(e.isRunning(), "tick before timeout should not stop");
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    e.tick();
    ASSERT(e.isTimedOut(), "tick after timeout should detect it");
    PASS();
}

static void test_tick_zero_timeout() {
    TEST("Tick: tick with zero timeout does not crash");
    auto content = typrpp::ContentProvider::fromString("hello");
    typrpp::Engine engine(typrpp::EngineMode::Strict, content, 0);
    engine.start();
    engine.tick();
    ASSERT(!engine.isError(), "tick with zero timeout should not cause error");
    engine.keyPress('h');
    engine.tick();
    ASSERT(!engine.isError(), "tick after key with zero timeout should not cause error");
    PASS();
}

// ===== Snapshot =====

static void test_snapshot_before_start() {
    TEST("Snapshot: before start returns idle state");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    auto snap = e.getSnapshot();
    ASSERT(snap.state() == typrpp::EngineState::Idle, "state should be Idle");
    ASSERT(snap.length() == 0, "text length should be 0");
    ASSERT(snap.cursorIndex() == 0, "cursor should be 0");
    ASSERT(snap.expectedChar() == '\0', "expectedChar should be null");
    PASS();
}

static void test_snapshot_after_start() {
    TEST("Snapshot: after start has text and first expected char");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    auto snap = e.getSnapshot();
    ASSERT(snap.state() == typrpp::EngineState::Running, "state should be Running");
    ASSERT(snap.length() > 0, "text should have content");
    ASSERT(snap.cursorIndex() == 0, "cursor should be at start");
    ASSERT(snap.expectedChar() == 'T', "expectedChar should be 'T'");
    PASS();
}

static void test_snapshot_incorrect_flags() {
    TEST("Snapshot: incorrect flags set on wrong key");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    e.keyPress('X');
    auto snap = e.getSnapshot();
    ASSERT(snap.cursorIndex() == 0, "cursor should not advance on wrong key in strict mode");
    ASSERT(snap.isIncorrect(0), "flag 0 should be set for wrong key");
    ASSERT(snap.expectedChar() == 'T', "expectedChar should still be 'T'");
    PASS();
}

static void test_snapshot_after_completion() {
    TEST("Snapshot: after completion cursor equals length");
    auto e = makeEngine(typrpp::EngineMode::Strict);
    e.start();
    std::string_view text = "The end!!!";
    for (char c : text) { e.keyPress(c); }
    auto snap = e.getSnapshot();
    ASSERT(snap.state() == typrpp::EngineState::Idle, "state should be Idle after completion");
    ASSERT(snap.stopCause() == typrpp::StopCause::Finished, "stopCause should be Finished");
    ASSERT(snap.cursorIndex() == snap.length(), "cursor should equal length");
    ASSERT(snap.expectedChar() == '\0', "expectedChar should be null after completion");
    ASSERT(snap.stats().correctKeystrokes == 10, "all 10 keystrokes should be correct");
    PASS();
}

static void test_snapshot_flow_backspace() {
    TEST("Snapshot: backspace clears incorrect flag in flow mode");
    auto e = makeEngine(typrpp::EngineMode::Flow);
    e.start();
    e.keyPress('X');
    auto snap1 = e.getSnapshot();
    ASSERT(snap1.isIncorrect(0), "flag should be set after X");
    e.backspacePress();
    auto snap2 = e.getSnapshot();
    ASSERT(!snap2.isIncorrect(0), "flag should be cleared after backspace");
    ASSERT(snap2.cursorIndex() == 0, "cursor should return to start");
    PASS();
}

static void test_snapshot_keystroke_text_survives() {
    TEST("Snapshot: text from deep copy survives engine keystroke");
    auto content = typrpp::ContentProvider::fromString("abcdefghij");
    typrpp::Engine engine(typrpp::EngineMode::Flow, content, 0);
    engine.start();
    engine.keyPress('a'); engine.keyPress('b');
    auto snap = engine.getSnapshot();
    std::string saved(snap.text());
    engine.keyPress('c');
    ASSERT(std::string(snap.text()) == saved, "snapshot text should not change after keystroke");
    PASS();
}

// ===== Enum toString =====

static void test_engine_state_to_string() {
    TEST("EngineState: toString returns correct strings");
    ASSERT(typrpp::toString(typrpp::EngineState::Idle) == "idle", "Idle -> idle");
    ASSERT(typrpp::toString(typrpp::EngineState::Running) == "running", "Running -> running");
    ASSERT(typrpp::toString(typrpp::EngineState::Paused) == "paused", "Paused -> paused");
    ASSERT(typrpp::toString(typrpp::EngineState::Error) == "error", "Error -> error");
    PASS();
}

static void test_stop_cause_to_string() {
    TEST("StopCause: toString returns correct strings");
    ASSERT(typrpp::toString(typrpp::StopCause::None) == "none", "None -> none");
    ASSERT(typrpp::toString(typrpp::StopCause::Timeout) == "timeout", "Timeout -> timeout");
    ASSERT(typrpp::toString(typrpp::StopCause::Finished) == "finished", "Finished -> finished");
    ASSERT(typrpp::toString(typrpp::StopCause::User) == "user", "User -> user");
    ASSERT(typrpp::toString(typrpp::StopCause::Error) == "error", "Error -> error");
    ASSERT(typrpp::toString(typrpp::StopCause::Unknown) == "unknown", "Unknown -> unknown");
    PASS();
}

// ===== Auto-save =====

static void test_auto_save_session() {
    TEST("Auto-save: saves session on completion");
    typrpp::Repository repo("test_autosave.db");
    auto& sharedContent = getSharedContent();
    sharedContent.reset();
    typrpp::Engine e(typrpp::EngineMode::Flow, sharedContent, 0);
    e.setAutoSave(repo, true);
    e.start();
    std::string_view text = "The end!!!";
    for (char c : text) { e.keyPress(c); }
    ASSERT(e.isCompleted(), "should be completed");
    auto all = repo.getAll();
    ASSERT(all.size() == 1, "should have 1 saved session");
    ASSERT(all[0].totalChars == 10, "totalChars should be 10");
    ASSERT(all[0].correctChars == 10, "correctChars should be 10");
    ASSERT(fabs(all[0].accuracy - 100.0) < 0.001, "accuracy should be ~100.0");
    remove("test_autosave.db");
    PASS();
}

// ===== Version =====

static void test_typrpp_version() {
    TEST("Version: typrpp::Version exposes static Major, Minor, Patch, and operator()");
    ASSERT(typrpp::Version::Major >= 0, "Major should be non-negative");
    ASSERT(typrpp::Version::Minor >= 0, "Minor should be non-negative");
    ASSERT(typrpp::Version::Patch >= 0, "Patch should be non-negative");
    auto s = typrpp::Version()();
    ASSERT(!s.empty(), "version string should not be empty");
    ASSERT(s.find('.') != std::string_view::npos, "version string should contain dots");
    PASS();
}

static void test_typr_version() {
    TEST("Version: libtypr version matches macros from C header");
    ASSERT(typrpp::EngineVersion::Major == TYPR_VERSION_MAJOR, "EngineVersion::Major should match TYPR_VERSION_MAJOR");
    ASSERT(typrpp::EngineVersion::Minor == TYPR_VERSION_MINOR, "EngineVersion::Minor should match TYPR_VERSION_MINOR");
    ASSERT(typrpp::EngineVersion::Patch == TYPR_VERSION_PATCH, "EngineVersion::Patch should match TYPR_VERSION_PATCH");
    std::string_view v(TYPR_VERSION_STRING);
    ASSERT(!v.empty(), "typr version string should not be empty");
    ASSERT(v.find('.') != std::string_view::npos, "typr version string should contain dots");
    ASSERT(typrpp::EngineVersion()() == v, "EngineVersion()() should match TYPR_VERSION_STRING");
    PASS();
}

int main() {
#if defined(_WIN32) && defined(_DEBUG)
    setvbuf(stdout, NULL, _IONBF, 0);
    suppress_msvc_popups();
#endif

    try {
        printf("=== typrpp Engine Test Suite ===\n\n");

        test_create_destroy();
        test_mode();
        test_timeout();
        test_state_transitions();
        test_pause_resume();
        test_reset();
        test_strict_correct_key();
        test_strict_incorrect_key();
        test_strict_backspace_disabled();
        test_flow_correct_key();
        test_flow_incorrect_key_advances();
        test_flow_backspace_correct();
        test_flow_backspace_incorrect();
        test_flow_backspace_at_start();
        test_session_complete_strict();
        test_session_complete_flow();
        test_callbacks();
        test_multiple_callbacks();
        test_signal_disconnect();
        test_callback_raii();
        test_callback_move();
        test_stats_accuracy();
        test_stats_before_start();
        test_error_already_running();
        test_error_not_running();
        test_ctypr_error();
        test_error_what_non_empty();
        test_pause_error_path();
        test_resume_error_path();
        test_timeout_zero_disabled();
        test_timeout_triggers();
        test_timeout_pause_does_not_accumulate();
        test_tick();
        test_tick_zero_timeout();

        test_snapshot_before_start();
        test_snapshot_after_start();
        test_snapshot_incorrect_flags();
        test_snapshot_after_completion();
        test_snapshot_flow_backspace();
        test_snapshot_keystroke_text_survives();
        test_engine_state_to_string();
        test_stop_cause_to_string();

        test_auto_save_session();

        test_typrpp_version();
        test_typr_version();

        fprintf(stderr, "\n=== Results: %d passed, %d failed, %d total ===\n",
               tests_passed, tests_failed, test_count);
    } catch (const std::exception& e) {
        fprintf(stderr, "\nFATAL: Unhandled std::exception: %s\n", e.what());
        return 1;
    } catch (...) {
        fprintf(stderr, "\nFATAL: Unhandled unknown exception\n");
        return 1;
    }

    // Explicitly reset sharedContent to destroy it while logger is still alive
    getSharedContent().reset();

    remove("test_autosave.db");

    return tests_failed > 0 ? 1 : 0;
}
