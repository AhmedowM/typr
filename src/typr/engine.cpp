#include "internal_helpers.hpp"
#include "stats_math.hpp"
#include "text_pipeline.hpp"
#include "utf8.hpp"

#include <typr/engine.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace typr {

namespace detail {
std::shared_ptr<IClock> makeSteadyClock();

struct EventBus {
    struct Entry {
        uint64_t id = 0;
        EventCallback callback;
    };

    uint64_t nextId = 1;
    std::vector<Entry> listeners;

    uint64_t subscribe(EventCallback cb) {
        const uint64_t id = nextId++;
        listeners.push_back(Entry{id, std::move(cb)});
        return id;
    }

    void unsubscribe(uint64_t id) noexcept {
        std::erase_if(listeners, [id](const Entry& e) { return e.id == id; });
    }

    void emit(const Event& ev) const {
        const auto snapshot = listeners;
        for (const auto& entry : snapshot) {
            if (entry.callback) {
                entry.callback(ev);
            }
        }
    }
};

} // namespace detail

// ── CallbackHandle ───────────────────────────────────────────────────────────

CallbackHandle::CallbackHandle(std::weak_ptr<detail::EventBus> bus, uint64_t id) noexcept
    : m_bus(std::move(bus)), m_id(id) {}

CallbackHandle::~CallbackHandle() {
    disconnect();
}

CallbackHandle::CallbackHandle(CallbackHandle&& other) noexcept
    : m_bus(std::move(other.m_bus)), m_id(std::exchange(other.m_id, 0)) {}

CallbackHandle& CallbackHandle::operator=(CallbackHandle&& other) noexcept {
    if (this != &other) {
        disconnect();
        m_bus = std::move(other.m_bus);
        m_id = std::exchange(other.m_id, 0);
    }
    return *this;
}

void CallbackHandle::disconnect() noexcept {
    if (m_id != 0) {
        if (auto bus = m_bus.lock()) {
            bus->unsubscribe(m_id);
        }
        m_id = 0;
        m_bus.reset();
    }
}

CallbackHandle::operator bool() const noexcept {
    return m_id != 0 && !m_bus.expired();
}

// ── Enum & TestMode Helpers ──────────────────────────────────────────────────

namespace {

[[nodiscard]] std::string toLowerAscii(std::string_view sv) {
    std::string out(sv);
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

[[nodiscard]] std::string currentUtcTimestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &utc);
    return std::string(buf);
}

[[nodiscard]] Word makeTargetWord(std::string targetUtf8) {
    Word w{};
    w.target = utf8::decodeAll(targetUtf8);
    w.targetUtf8 = std::move(targetUtf8);
    return w;
}

void rebuildTypedUtf8(Word& word) {
    word.typedUtf8.clear();
    for (char32_t cp : word.typed) {
        utf8::appendCodepoint(cp, word.typedUtf8);
    }
}

} // namespace

std::string_view toString(TestModeKind kind) noexcept {
    switch (kind) {
        case TestModeKind::Time:  return "time";
        case TestModeKind::Words: return "words";
        case TestModeKind::Quote: return "quote";
        case TestModeKind::Zen:   return "zen";
    }
    return "unknown";
}

std::string_view toString(StopOnError policy) noexcept {
    switch (policy) {
        case StopOnError::Off:    return "off";
        case StopOnError::Letter: return "letter";
        case StopOnError::Word:   return "word";
    }
    return "unknown";
}

std::string_view toString(ConfidenceMode mode) noexcept {
    switch (mode) {
        case ConfidenceMode::Off: return "off";
        case ConfidenceMode::On:  return "on";
        case ConfidenceMode::Max: return "max";
    }
    return "unknown";
}

Result<StopOnError> stopOnErrorFromString(std::string_view text) {
    const std::string lower = toLowerAscii(text);
    if (lower == "off" || lower == "flow") return StopOnError::Off;
    if (lower == "letter" || lower == "strict") return StopOnError::Letter;
    if (lower == "word") return StopOnError::Word;
    return makeError(ErrorCode::InvalidMode, "Unknown StopOnError policy: " + std::string(text));
}

Result<ConfidenceMode> confidenceModeFromString(std::string_view text) {
    const std::string lower = toLowerAscii(text);
    if (lower == "off") return ConfidenceMode::Off;
    if (lower == "on")  return ConfidenceMode::On;
    if (lower == "max") return ConfidenceMode::Max;
    return makeError(ErrorCode::InvalidMode, "Unknown ConfidenceMode: " + std::string(text));
}

std::string TestMode::label() const {
    switch (kind) {
        case TestModeKind::Time:  return "time:" + std::to_string(duration.count());
        case TestModeKind::Words: return "words:" + std::to_string(wordCount);
        case TestModeKind::Quote: return "quote";
        case TestModeKind::Zen:   return "zen";
    }
    return "unknown";
}

// ── Engine::Impl ─────────────────────────────────────────────────────────────

struct Engine::Impl {
    EngineConfig config;
    std::shared_ptr<detail::EventBus> bus = std::make_shared<detail::EventBus>();
    detail::WordGenerator generator;

    EngineState state = EngineState::Idle;
    FinishReason finishReason = FinishReason::None;

    std::vector<Word> words;
    size_t activeWordIndex = 0;
    size_t activeCharIndex = 0;
    std::optional<QuoteMeta> quote;

    // Timing state
    bool timerStarted = false;
    IClock::TimePoint startTime{};
    IClock::TimePoint pauseStart{};
    IClock::TimePoint lastKeystrokeTime{};
    std::chrono::nanoseconds accumulatedPaused{0};
    std::chrono::milliseconds frozenDuration{0};

    // Keystroke & telemetry state
    uint32_t correctKeystrokes = 0;
    uint32_t incorrectKeystrokes = 0;
    uint32_t totalKeystrokes = 0;

    uint32_t lastRecordedSecond = 0;
    uint32_t intervalKeystrokes = 0;
    uint32_t intervalErrors = 0;
    std::vector<TimelineSample> timeline;
    std::map<char32_t, KeyStat> keyStatMap;

    explicit Impl(EngineConfig cfg)
        : config(std::move(cfg)), generator(config.modifiers) {
        if (!config.clock) {
            config.clock = detail::makeSteadyClock();
        }
    }

    [[nodiscard]] std::chrono::milliseconds elapsedDuration() const noexcept {
        if (state == EngineState::Idle || state == EngineState::Ready || !timerStarted) {
            return std::chrono::milliseconds{0};
        }
        if (state == EngineState::Finished || state == EngineState::Error) {
            return frozenDuration;
        }
        const auto refNow = (state == EngineState::Paused) ? pauseStart : config.clock->now();
        const auto raw = refNow - startTime - accumulatedPaused;
        if (raw <= std::chrono::nanoseconds{0}) {
            return std::chrono::milliseconds{0};
        }
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(raw);
        if (config.testMode.kind == TestModeKind::Time && config.testMode.duration.count() > 0) {
            const auto limitMs = std::chrono::duration_cast<std::chrono::milliseconds>(config.testMode.duration);
            if (ms > limitMs) {
                ms = limitMs;
            }
        }
        return ms;
    }

    [[nodiscard]] CharStats computeCharStats() const noexcept {
        CharStats cs{};
        if (words.empty()) {
            return cs;
        }
        const size_t limit = std::min(activeWordIndex + 1, words.size());
        for (size_t i = 0; i < limit; ++i) {
            const Word& w = words[i];
            if (config.testMode.kind == TestModeKind::Zen) {
                cs.correct += static_cast<uint32_t>(w.typed.size());
                if (w.completed && i < activeWordIndex) {
                    cs.correct += 1;
                }
                continue;
            }

            if (w.completed) {
                if (w.isCorrect()) {
                    cs.correct += static_cast<uint32_t>(w.target.size());
                    if (i < activeWordIndex) {
                        cs.correct += 1; // Space between completed correct word and next word
                    }
                } else {
                    for (size_t j = 0; j < w.target.size(); ++j) {
                        if (j < w.typed.size()) {
                            if (w.typed[j] == w.target[j]) {
                                cs.correct += 1;
                            } else {
                                cs.incorrect += 1;
                            }
                        } else {
                            cs.missed += 1;
                        }
                    }
                    if (w.typed.size() > w.target.size()) {
                        cs.extra += static_cast<uint32_t>(w.typed.size() - w.target.size());
                    }
                }
            } else {
                // Active (in-progress) word
                for (size_t j = 0; j < w.typed.size(); ++j) {
                    if (j < w.target.size()) {
                        if (w.typed[j] == w.target[j]) {
                            cs.correct += 1;
                        } else {
                            cs.incorrect += 1;
                        }
                    } else {
                        cs.extra += 1;
                    }
                }
            }
        }
        return cs;
    }

    [[nodiscard]] std::vector<KeyStat> buildKeyStatsVector() const {
        std::vector<KeyStat> out;
        out.reserve(keyStatMap.size());
        for (const auto& [cp, stat] : keyStatMap) {
            out.push_back(stat);
        }
        return out;
    }

    [[nodiscard]] LiveMetrics buildLiveMetrics() const noexcept {
        return detail::computeLiveMetrics(
            computeCharStats(),
            correctKeystrokes,
            totalKeystrokes,
            elapsedDuration(),
            timeline);
    }

    [[nodiscard]] SessionStats buildStats() const {
        const LiveMetrics live = buildLiveMetrics();
        SessionStats s{};
        s.timestamp = currentUtcTimestamp();
        s.duration = live.duration;
        s.chars = live.chars;
        s.correctKeystrokes = live.correctKeystrokes;
        s.incorrectKeystrokes = live.incorrectKeystrokes;
        s.totalKeystrokes = live.totalKeystrokes;
        s.accuracy = live.accuracy;
        s.wpm = live.wpm;
        s.wpmRaw = live.wpmRaw;
        s.consistency = live.consistency;
        s.timeline = timeline;
        s.keyStats = buildKeyStatsVector();
        return s;
    }

    void recordKeyLatency(char32_t cp, bool hit, double latencyMs) {
        auto& ks = keyStatMap[cp];
        ks.codepoint = cp;
        if (hit) {
            ks.hits += 1;
        } else {
            ks.misses += 1;
        }
        ks.totalLatencyMs += latencyMs;
    }

    void flushTimelineUpTo(std::chrono::milliseconds elapsed) {
        if (!timerStarted) {
            return;
        }
        const uint32_t currentSec = static_cast<uint32_t>(elapsed.count() / 1000);
        if (currentSec <= lastRecordedSecond) {
            return;
        }

        const CharStats chars = computeCharStats();
        const double totalMinutes = static_cast<double>(elapsed.count()) / 60000.0;
        const double cumWpm = totalMinutes > 0.0
            ? (static_cast<double>(chars.correct) / 5.0) / totalMinutes
            : 0.0;

        for (uint32_t sec = lastRecordedSecond + 1; sec <= currentSec; ++sec) {
            const bool isLatest = (sec == currentSec);
            const uint32_t ks = isLatest ? intervalKeystrokes : 0u;
            const uint32_t errs = isLatest ? intervalErrors : 0u;
            const double burstRawWpm = (static_cast<double>(ks) / 5.0) * 60.0;
            timeline.push_back(TimelineSample{
                .second = sec,
                .wpm = cumWpm,
                .rawWpm = burstRawWpm,
                .errors = errs,
            });
        }

        lastRecordedSecond = currentSec;
        intervalKeystrokes = 0;
        intervalErrors = 0;
    }

    Result<void> appendFromProvider(bool applyModifiers, bool captureQuoteMeta) {
        if (!config.contentProvider) {
            return makeError(ErrorCode::InvalidArgument, "No content provider configured");
        }
        auto chunkRes = config.contentProvider->nextChunk();
        if (!chunkRes) {
            return std::unexpected(chunkRes.error());
        }

        auto rawWords = detail::tokenizeWords(chunkRes->text, config.normalizer);
        if (rawWords.empty()) {
            return makeError(ErrorCode::EmptyContent, "Content provider returned empty normalized text");
        }

        if (captureQuoteMeta && !quote.has_value()) {
            quote = chunkRes->quote;
        }

        std::vector<std::string> finalWords = applyModifiers
            ? generator.transform(rawWords)
            : std::move(rawWords);

        words.reserve(words.size() + finalWords.size());
        for (auto& w : finalWords) {
            words.push_back(makeTargetWord(std::move(w)));
        }
        return {};
    }

    void maybeRefillForTimeMode() {
        if (config.testMode.kind != TestModeKind::Time || !config.contentProvider) {
            return;
        }
        const size_t remaining = (activeWordIndex < words.size()) ? (words.size() - activeWordIndex) : 0;
        if (remaining >= 25) {
            return;
        }
        if (config.contentProvider->isExhausted()) {
            config.contentProvider->reset();
        }
        auto res = appendFromProvider(true, false);
        if (!res) {
            emitLog(config.logSink, LogLevel::Warn, "Time mode refill failed: " + res.error().message);
        }
    }

    void persistSessionIfEnabled(const SessionStats& finalStats) {
        if (!config.autoSaveEnabled || !config.autoSaveRepo) {
            return;
        }
        SessionData data{};
        data.timestamp = finalStats.timestamp;
        data.mode = config.testMode.label();
        data.correctChars = static_cast<int64_t>(finalStats.chars.correct);
        data.incorrectChars = static_cast<int64_t>(finalStats.chars.incorrect);
        data.extraChars = static_cast<int64_t>(finalStats.chars.extra);
        data.missedChars = static_cast<int64_t>(finalStats.chars.missed);
        data.durationMs = finalStats.duration.count();
        data.wpm = finalStats.wpm;
        data.wpmRaw = finalStats.wpmRaw;
        data.accuracy = finalStats.accuracy;
        data.consistency = finalStats.consistency;

        auto saveRes = config.autoSaveRepo->saveSession(data);
        if (!saveRes) {
            emitLog(config.logSink, LogLevel::Warn, "Auto-save failed: " + saveRes.error().message);
        }
    }

    void finishSession(FinishReason reason) {
        const auto elapsed = elapsedDuration();
        flushTimelineUpTo(elapsed);
        frozenDuration = elapsed;
        state = (reason == FinishReason::Error) ? EngineState::Error : EngineState::Finished;
        finishReason = reason;

        const SessionStats finalStats = buildStats();
        if (reason != FinishReason::Error && reason != FinishReason::Failed && totalKeystrokes > 0) {
            persistSessionIfEnabled(finalStats);
            if (config.autoSaveEnabled && config.autoSaveRepo && !finalStats.keyStats.empty()) {
                [[maybe_unused]] auto ksRes = config.autoSaveRepo->recordKeyStats(finalStats.keyStats);
            }
        }
        bus->emit(FinishedEvent{reason, finalStats});
    }

    bool checkRulesViolation(bool keystrokeIncorrect) {
        if (state != EngineState::Running || config.testMode.kind == TestModeKind::Zen) {
            return false;
        }
        if (config.rules.suddenDeath && keystrokeIncorrect) {
            finishSession(FinishReason::Failed);
            return true;
        }
        if (config.rules.minAccuracy > 0.0 && totalKeystrokes >= 5) {
            const double acc = (static_cast<double>(correctKeystrokes) /
                                static_cast<double>(totalKeystrokes)) * 100.0;
            if (acc < config.rules.minAccuracy) {
                finishSession(FinishReason::Failed);
                return true;
            }
        }
        if (config.rules.minWpm > 0.0 && timerStarted) {
            const auto elapsed = elapsedDuration();
            if (elapsed.count() >= 3000) {
                const CharStats cs = computeCharStats();
                const double minutes = static_cast<double>(elapsed.count()) / 60000.0;
                const double wpm = minutes > 0.0 ? (static_cast<double>(cs.correct) / 5.0) / minutes : 0.0;
                if (wpm < config.rules.minWpm) {
                    finishSession(FinishReason::Failed);
                    return true;
                }
            }
        }
        return false;
    }

    bool checkTimeout() {
        if (state != EngineState::Running || !timerStarted) {
            return false;
        }
        if (config.testMode.kind != TestModeKind::Time || config.testMode.duration.count() <= 0) {
            return false;
        }
        const auto elapsed = elapsedDuration();
        flushTimelineUpTo(elapsed);
        const auto limitMs = std::chrono::duration_cast<std::chrono::milliseconds>(config.testMode.duration);
        if (elapsed >= limitMs) {
            finishSession(FinishReason::TimedOut);
            return true;
        }
        return false;
    }

    void resetSessionData() {
        words.clear();
        activeWordIndex = 0;
        activeCharIndex = 0;
        quote.reset();
        timerStarted = false;
        accumulatedPaused = std::chrono::nanoseconds{0};
        frozenDuration = std::chrono::milliseconds{0};
        correctKeystrokes = 0;
        incorrectKeystrokes = 0;
        totalKeystrokes = 0;
        lastRecordedSecond = 0;
        intervalKeystrokes = 0;
        intervalErrors = 0;
        timeline.clear();
        keyStatMap.clear();
    }
};

// ── Engine Public API ────────────────────────────────────────────────────────

Engine::Engine(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl)) {}

Engine::~Engine() = default;
Engine::Engine(Engine&&) noexcept = default;
Engine& Engine::operator=(Engine&&) noexcept = default;

Result<Engine> Engine::create(EngineConfig config) {
    if (config.testMode.kind != TestModeKind::Zen && !config.contentProvider) {
        return makeError(ErrorCode::InvalidArgument, "EngineConfig::contentProvider must not be null for non-Zen modes");
    }
    if (config.testMode.kind == TestModeKind::Time && config.testMode.duration.count() <= 0) {
        return makeError(ErrorCode::InvalidArgument, "Time mode requires a positive duration");
    }
    if (config.testMode.kind == TestModeKind::Words && config.testMode.wordCount == 0) {
        return makeError(ErrorCode::InvalidArgument, "Words mode requires a positive wordCount");
    }
    auto impl = std::make_unique<Impl>(std::move(config));
    return Engine(std::move(impl));
}

Result<void> Engine::start() {
    auto& d = *m_impl;
    if (d.state == EngineState::Ready || d.state == EngineState::Running || d.state == EngineState::Paused) {
        return makeError(ErrorCode::AlreadyRunning, "Engine session is already active");
    }

    d.resetSessionData();
    d.generator.reset(d.config.modifiers);

    if (d.config.testMode.kind == TestModeKind::Zen) {
        d.words.push_back(Word{});
    } else {
        if (!d.config.contentProvider) {
            d.state = EngineState::Error;
            d.finishReason = FinishReason::Error;
            const Error err{ErrorCode::InvalidArgument, "No content provider configured"};
            d.bus->emit(ErrorEvent{err});
            return std::unexpected(err);
        }

        if (d.config.contentProvider->isExhausted()) {
            d.config.contentProvider->reset();
        }

        const bool applyMods = (d.config.testMode.kind == TestModeKind::Time ||
                                d.config.testMode.kind == TestModeKind::Words);
        const bool isQuote = (d.config.testMode.kind == TestModeKind::Quote);

        const size_t targetCount = (d.config.testMode.kind == TestModeKind::Words)
            ? d.config.testMode.wordCount
            : (d.config.testMode.kind == TestModeKind::Time ? 60 : 1);

        // Fetch initial batch (loop if provider returns smaller chunks than targetCount)
        constexpr int kMaxFetches = 16;
        int fetches = 0;
        while (d.words.size() < targetCount && fetches < kMaxFetches) {
            ++fetches;
            auto res = d.appendFromProvider(applyMods, isQuote);
            if (!res) {
                if (d.words.empty()) {
                    d.state = EngineState::Error;
                    d.finishReason = FinishReason::Error;
                    d.bus->emit(ErrorEvent{res.error()});
                    return std::unexpected(res.error());
                }
                break;
            }
            if (isQuote) {
                break;
            }
            if (d.config.contentProvider->isExhausted()) {
                if (d.config.testMode.kind == TestModeKind::Time) {
                    d.config.contentProvider->reset();
                } else {
                    break;
                }
            }
        }

        if (d.config.testMode.kind == TestModeKind::Words && d.words.size() > d.config.testMode.wordCount) {
            d.words.resize(d.config.testMode.wordCount);
        }
    }

    if (d.words.empty()) {
        d.state = EngineState::Error;
        d.finishReason = FinishReason::Error;
        const Error err{ErrorCode::EmptyContent, "No words available to start session"};
        d.bus->emit(ErrorEvent{err});
        return std::unexpected(err);
    }

    d.state = EngineState::Ready;
    d.finishReason = FinishReason::None;
    d.bus->emit(ReadyEvent{});
    return {};
}

Result<void> Engine::stop() {
    auto& d = *m_impl;
    if (d.state == EngineState::Finished) {
        return {};
    }
    if (d.state != EngineState::Ready && d.state != EngineState::Running && d.state != EngineState::Paused) {
        return makeError(ErrorCode::NotRunning, "Engine is not active");
    }
    d.finishSession(FinishReason::Stopped);
    return {};
}

Result<void> Engine::pause() {
    auto& d = *m_impl;
    if (d.state != EngineState::Running) {
        return makeError(ErrorCode::NotRunning, "Engine is not running");
    }
    d.pauseStart = d.config.clock->now();
    d.state = EngineState::Paused;
    d.bus->emit(PausedEvent{});
    return {};
}

Result<void> Engine::resume() {
    auto& d = *m_impl;
    if (d.state != EngineState::Paused) {
        return makeError(ErrorCode::NotRunning, "Engine is not paused");
    }
    const auto now = d.config.clock->now();
    d.accumulatedPaused += (now - d.pauseStart);
    d.lastKeystrokeTime = now;
    d.state = EngineState::Running;
    d.bus->emit(ResumedEvent{});
    return {};
}

void Engine::reset() {
    auto& d = *m_impl;
    d.resetSessionData();
    d.state = EngineState::Idle;
    d.finishReason = FinishReason::None;
}

Result<void> Engine::restart() {
    reset();
    return start();
}

void Engine::tick() {
    auto& d = *m_impl;
    if (d.state != EngineState::Running) {
        return;
    }
    if (!d.checkTimeout()) {
        d.flushTimelineUpTo(d.elapsedDuration());
        (void)d.checkRulesViolation(false);
    }
}

void Engine::keyPress(char32_t codepoint) {
    auto& d = *m_impl;
    if (d.state != EngineState::Ready && d.state != EngineState::Running) {
        return;
    }
    if (codepoint < 0x20 || codepoint == 0x7F) {
        return;
    }

    if (d.state == EngineState::Running && d.checkTimeout()) {
        return;
    }

    // Space handling (word advance)
    if (codepoint == U' ') {
        if (d.state != EngineState::Running || d.activeWordIndex >= d.words.size()) {
            return;
        }
        Word& active = d.words[d.activeWordIndex];
        if (active.typed.empty()) {
            return; // Ignore space at start of an untyped word
        }

        if (d.config.testMode.kind == TestModeKind::Zen) {
            active.completed = true;
            d.totalKeystrokes += 1;
            d.correctKeystrokes += 1;
            d.intervalKeystrokes += 1;
            d.bus->emit(WordCompletedEvent{d.activeWordIndex, true});

            d.words.push_back(Word{});
            d.activeWordIndex += 1;
            d.activeCharIndex = 0;
            d.flushTimelineUpTo(d.elapsedDuration());
            return;
        }

        const bool wordOk = active.isCorrect();
        if (d.config.stopOnError == StopOnError::Word && !wordOk) {
            d.totalKeystrokes += 1;
            d.incorrectKeystrokes += 1;
            d.intervalKeystrokes += 1;
            d.intervalErrors += 1;
            d.flushTimelineUpTo(d.elapsedDuration());
            return;
        }

        active.completed = true;
        d.totalKeystrokes += 1;
        d.intervalKeystrokes += 1;
        if (wordOk) {
            d.correctKeystrokes += 1;
        } else {
            d.incorrectKeystrokes += 1;
            d.intervalErrors += 1;
        }
        d.bus->emit(WordCompletedEvent{d.activeWordIndex, wordOk});

        if (d.activeWordIndex + 1 >= d.words.size()) {
            if (d.config.testMode.kind == TestModeKind::Time) {
                d.maybeRefillForTimeMode();
            }
            if (d.activeWordIndex + 1 >= d.words.size()) {
                d.finishSession(FinishReason::Completed);
                return;
            }
        }

        d.activeWordIndex += 1;
        d.activeCharIndex = 0;
        d.maybeRefillForTimeMode();
        d.flushTimelineUpTo(d.elapsedDuration());
        return;
    }

    // First printable keystroke transitions Ready -> Running and starts the clock.
    const auto now = d.config.clock->now();
    double latencyMs = 0.0;
    if (d.state == EngineState::Ready) {
        d.state = EngineState::Running;
        d.timerStarted = true;
        d.startTime = now;
        d.lastKeystrokeTime = now;
        d.bus->emit(StartedEvent{});
    } else {
        const auto deltaUs = std::chrono::duration_cast<std::chrono::microseconds>(now - d.lastKeystrokeTime).count();
        latencyMs = deltaUs > 0 ? static_cast<double>(deltaUs) / 1000.0 : 0.0;
        d.lastKeystrokeTime = now;
    }

    if (d.activeWordIndex >= d.words.size()) {
        return;
    }

    Word& active = d.words[d.activeWordIndex];
    const size_t pos = active.typed.size();

    if (d.config.testMode.kind == TestModeKind::Zen) {
        active.typed.push_back(codepoint);
        utf8::appendCodepoint(codepoint, active.typedUtf8);
        d.activeCharIndex = active.typed.size();
        d.totalKeystrokes += 1;
        d.correctKeystrokes += 1;
        d.intervalKeystrokes += 1;
        d.recordKeyLatency(codepoint, true, latencyMs);
        d.bus->emit(KeystrokeEvent{codepoint, codepoint, d.activeWordIndex, pos, true, false});
        d.flushTimelineUpTo(d.elapsedDuration());
        return;
    }

    bool keystrokeWrong = false;
    if (pos < active.target.size()) {
        const char32_t expected = active.target[pos];
        const bool isCorrect = (codepoint == expected);
        keystrokeWrong = !isCorrect;
        d.totalKeystrokes += 1;
        d.intervalKeystrokes += 1;
        d.recordKeyLatency(expected, isCorrect, latencyMs);

        if (isCorrect) {
            d.correctKeystrokes += 1;
            active.typed.push_back(codepoint);
            utf8::appendCodepoint(codepoint, active.typedUtf8);
            d.activeCharIndex = active.typed.size();
        } else {
            d.incorrectKeystrokes += 1;
            d.intervalErrors += 1;
            if (d.config.stopOnError != StopOnError::Letter) {
                active.typed.push_back(codepoint);
                utf8::appendCodepoint(codepoint, active.typedUtf8);
                d.activeCharIndex = active.typed.size();
            }
        }

        d.bus->emit(KeystrokeEvent{codepoint, expected, d.activeWordIndex, pos, isCorrect, false});
    } else {
        // Extra overflow character beyond target word length
        const size_t extraCount = pos - active.target.size();
        if (d.config.stopOnError == StopOnError::Letter) {
            keystrokeWrong = true;
            d.totalKeystrokes += 1;
            d.incorrectKeystrokes += 1;
            d.intervalKeystrokes += 1;
            d.intervalErrors += 1;
            d.bus->emit(KeystrokeEvent{codepoint, 0, d.activeWordIndex, pos, false, true});
        } else if (extraCount < d.config.maxExtraChars) {
            keystrokeWrong = true;
            d.totalKeystrokes += 1;
            d.incorrectKeystrokes += 1;
            d.intervalKeystrokes += 1;
            d.intervalErrors += 1;
            active.typed.push_back(codepoint);
            utf8::appendCodepoint(codepoint, active.typedUtf8);
            d.activeCharIndex = active.typed.size();
            d.bus->emit(KeystrokeEvent{codepoint, 0, d.activeWordIndex, pos, false, true});
        }
    }

    if (d.checkRulesViolation(keystrokeWrong)) {
        return;
    }

    // Auto-complete final word in Words and Quote modes when matched exactly.
    if ((d.config.testMode.kind == TestModeKind::Words || d.config.testMode.kind == TestModeKind::Quote) &&
        d.activeWordIndex + 1 == d.words.size() &&
        active.isCorrect()) {
        active.completed = true;
        d.bus->emit(WordCompletedEvent{d.activeWordIndex, true});
        d.finishSession(FinishReason::Completed);
        return;
    }

    d.flushTimelineUpTo(d.elapsedDuration());
}

void Engine::keyPress(char ch) {
    keyPress(static_cast<char32_t>(static_cast<unsigned char>(ch)));
}

void Engine::keyPressUtf8(std::string_view utf8Char) {
    if (utf8Char.empty()) {
        return;
    }
    size_t offset = 0;
    const char32_t cp = utf8::decodeNext(utf8Char, offset);
    keyPress(cp);
}

void Engine::backspacePress() {
    auto& d = *m_impl;
    if (d.state != EngineState::Running || d.config.confidenceMode == ConfidenceMode::Max) {
        return;
    }
    if (d.checkTimeout() || d.activeWordIndex >= d.words.size()) {
        return;
    }

    Word& active = d.words[d.activeWordIndex];
    if (!active.typed.empty()) {
        active.typed.pop_back();
        rebuildTypedUtf8(active);
        d.activeCharIndex = active.typed.size();
        d.bus->emit(BackspaceEvent{d.activeWordIndex, d.activeCharIndex, false});
        return;
    }

    // Backspace into previous word if ConfidenceMode::Off and previous word has error (or Zen mode)
    if (d.activeWordIndex > 0 && d.config.confidenceMode == ConfidenceMode::Off) {
        Word& prev = d.words[d.activeWordIndex - 1];
        if (d.config.testMode.kind == TestModeKind::Zen || prev.hasError()) {
            if (d.config.testMode.kind == TestModeKind::Zen && active.typed.empty()) {
                d.words.pop_back();
            }
            d.activeWordIndex -= 1;
            prev.completed = false;
            d.activeCharIndex = prev.typed.size();
            d.bus->emit(BackspaceEvent{d.activeWordIndex, d.activeCharIndex, false});
        }
    }
}

void Engine::backspaceWord() {
    auto& d = *m_impl;
    if (d.state != EngineState::Running || d.config.confidenceMode == ConfidenceMode::Max) {
        return;
    }
    if (d.checkTimeout() || d.activeWordIndex >= d.words.size()) {
        return;
    }

    Word& active = d.words[d.activeWordIndex];
    if (!active.typed.empty()) {
        active.typed.clear();
        active.typedUtf8.clear();
        d.activeCharIndex = 0;
        d.bus->emit(BackspaceEvent{d.activeWordIndex, 0, true});
        return;
    }

    if (d.activeWordIndex > 0 && d.config.confidenceMode == ConfidenceMode::Off) {
        Word& prev = d.words[d.activeWordIndex - 1];
        if (d.config.testMode.kind == TestModeKind::Zen || prev.hasError()) {
            if (d.config.testMode.kind == TestModeKind::Zen && active.typed.empty()) {
                d.words.pop_back();
            }
            d.activeWordIndex -= 1;
            prev.completed = false;
            prev.typed.clear();
            prev.typedUtf8.clear();
            d.activeCharIndex = 0;
            d.bus->emit(BackspaceEvent{d.activeWordIndex, 0, true});
        }
    }
}

EngineState Engine::state() const noexcept {
    return m_impl->state;
}

FinishReason Engine::finishReason() const noexcept {
    return m_impl->finishReason;
}

std::chrono::milliseconds Engine::remainingTime() const noexcept {
    const auto& d = *m_impl;
    if (d.config.testMode.kind != TestModeKind::Time || d.config.testMode.duration.count() <= 0) {
        return std::chrono::milliseconds{0};
    }
    const auto limitMs = std::chrono::duration_cast<std::chrono::milliseconds>(d.config.testMode.duration);
    const auto elapsed = d.elapsedDuration();
    return elapsed < limitMs ? (limitMs - elapsed) : std::chrono::milliseconds{0};
}

SessionStats Engine::stats() const {
    return m_impl->buildStats();
}

SnapshotView Engine::snapshotView() const {
    const auto& d = *m_impl;
    return SnapshotView{
        .words = d.words,
        .activeWordIndex = d.activeWordIndex,
        .activeCharIndex = d.activeCharIndex,
        .quote = d.quote,
        .metrics = d.buildLiveMetrics(),
        .state = d.state,
        .finishReason = d.finishReason,
    };
}

Snapshot Engine::snapshot() const {
    const auto& d = *m_impl;
    return Snapshot{
        .words = d.words,
        .activeWordIndex = d.activeWordIndex,
        .activeCharIndex = d.activeCharIndex,
        .quote = d.quote,
        .metrics = d.buildLiveMetrics(),
        .state = d.state,
        .finishReason = d.finishReason,
    };
}

const TestMode& Engine::testMode() const noexcept {
    return m_impl->config.testMode;
}

Result<void> Engine::setTestMode(TestMode mode) noexcept {
    auto& d = *m_impl;
    if (d.state == EngineState::Running || d.state == EngineState::Paused) {
        return makeError(ErrorCode::AlreadyRunning, "Cannot change testMode while session is active");
    }
    if (mode.kind == TestModeKind::Time && mode.duration.count() <= 0) {
        return makeError(ErrorCode::InvalidArgument, "Time mode requires a positive duration");
    }
    if (mode.kind == TestModeKind::Words && mode.wordCount == 0) {
        return makeError(ErrorCode::InvalidArgument, "Words mode requires a positive wordCount");
    }
    d.config.testMode = mode;
    return {};
}

StopOnError Engine::stopOnError() const noexcept {
    return m_impl->config.stopOnError;
}

void Engine::setStopOnError(StopOnError policy) noexcept {
    m_impl->config.stopOnError = policy;
}

ConfidenceMode Engine::confidenceMode() const noexcept {
    return m_impl->config.confidenceMode;
}

void Engine::setConfidenceMode(ConfidenceMode mode) noexcept {
    m_impl->config.confidenceMode = mode;
}

const TextModifiers& Engine::modifiers() const noexcept {
    return m_impl->config.modifiers;
}

Result<void> Engine::setModifiers(TextModifiers modifiers) noexcept {
    auto& d = *m_impl;
    if (d.state == EngineState::Running || d.state == EngineState::Paused) {
        return makeError(ErrorCode::AlreadyRunning, "Cannot change modifiers while session is active");
    }
    d.config.modifiers = modifiers;
    return {};
}

const SessionRules& Engine::rules() const noexcept {
    return m_impl->config.rules;
}

void Engine::setRules(SessionRules rules) noexcept {
    m_impl->config.rules = rules;
}

Result<void> Engine::setContentProvider(std::shared_ptr<IContentProvider> provider) {
    auto& d = *m_impl;
    if (d.state == EngineState::Running || d.state == EngineState::Paused) {
        return makeError(ErrorCode::AlreadyRunning, "Cannot change contentProvider while session is active");
    }
    d.config.contentProvider = std::move(provider);
    return {};
}

void Engine::setAutoSave(std::shared_ptr<IRepository> repo, bool enabled) {
    m_impl->config.autoSaveRepo = std::move(repo);
    m_impl->config.autoSaveEnabled = enabled;
}

void Engine::setLogSink(LogSink sink) {
    m_impl->config.logSink = std::move(sink);
}

CallbackHandle Engine::onEvent(EventCallback callback) {
    if (!callback) {
        return CallbackHandle{};
    }
    const uint64_t id = m_impl->bus->subscribe(std::move(callback));
    return CallbackHandle(m_impl->bus, id);
}

} // namespace typr
