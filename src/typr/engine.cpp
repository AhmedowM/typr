#include <typr/engine.hpp>
#include <typr/utf8.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

namespace typr {

namespace detail {

struct EventBus {
    struct Entry {
        uint64_t id = 0;
        EventCallback callback;
    };

    uint64_t nextId = 1;
    std::vector<Entry> listeners;

    [[nodiscard]] uint64_t subscribe(EventCallback cb) {
        const uint64_t id = nextId++;
        listeners.push_back(Entry{id, std::move(cb)});
        return id;
    }

    void unsubscribe(uint64_t id) noexcept {
        std::erase_if(listeners, [id](const Entry& e) { return e.id == id; });
    }

    void emit(const Event& event) const {
        // Copy active callbacks so listeners can safely disconnect during dispatch.
        const auto snapshot = listeners;
        for (const auto& entry : snapshot) {
            if (entry.callback) {
                entry.callback(event);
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

// ── EngineMode helpers ───────────────────────────────────────────────────────

namespace {

[[nodiscard]] std::string toLowerAscii(std::string_view sv) {
    std::string out(sv);
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

[[nodiscard]] std::string currentUtcIsoTimestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm tmInfo{};
#if defined(_WIN32)
    gmtime_s(&tmInfo, &now);
#else
    gmtime_r(&now, &tmInfo);
#endif
    std::array<char, 24> buf{};
    const size_t n = std::strftime(buf.data(), buf.size(), "%Y-%m-%dT%H:%M:%S", &tmInfo);
    return std::string(buf.data(), n);
}

} // namespace

std::string_view toString(EngineMode mode) noexcept {
    switch (mode) {
        case EngineMode::Strict: return "strict";
        case EngineMode::Flow:   return "flow";
    }
    return "unknown";
}

Result<EngineMode> engineModeFromString(std::string_view text) {
    const std::string lower = toLowerAscii(text);
    if (lower == "strict") return EngineMode::Strict;
    if (lower == "flow")   return EngineMode::Flow;
    return makeError(ErrorCode::InvalidMode, "Unknown engine mode: " + std::string(text));
}

// ── Engine::Impl ─────────────────────────────────────────────────────────────

struct Engine::Impl {
    EngineMode mode = EngineMode::Strict;
    std::chrono::seconds timeout{0};
    TimerStart timerStart = TimerStart::OnStart;
    bool continuousSegments = false;

    EngineState state = EngineState::Idle;
    StopCause stopCause = StopCause::None;

    std::shared_ptr<IContentProvider> contentProvider;
    std::shared_ptr<IRepository> autoSaveRepo;
    bool autoSaveEnabled = false;
    std::shared_ptr<ILogger> logger;
    std::shared_ptr<IClock> clock;
    std::shared_ptr<detail::EventBus> bus = std::make_shared<detail::EventBus>();

    // Active segment state
    std::string text;
    std::vector<char32_t> codepoints;
    std::vector<uint8_t> incorrectFlags;
    size_t cursorIndex = 0;
    size_t segmentIndex = 0;
    uint64_t priorSegmentsChars = 0;

    // Timing & metrics
    IClock::TimePoint segmentStartTime{};
    std::chrono::milliseconds accumulatedTime{0};
    bool timingActive = false;
    std::string cachedTimestamp;

    uint32_t correctKeystrokes = 0;
    uint32_t totalKeystrokes = 0;

    void log(LogLevel lvl, std::string_view msg) const {
        if (logger) {
            logger->log(lvl, msg);
        }
    }

    [[nodiscard]] std::chrono::milliseconds elapsedMs() const noexcept {
        if (!timingActive) {
            return accumulatedTime;
        }
        const auto now = clock->now();
        const auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(now - segmentStartTime);
        return accumulatedTime + std::max(delta, std::chrono::milliseconds{0});
    }

    void flushTime() noexcept {
        if (!timingActive) {
            return;
        }
        const auto now = clock->now();
        const auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(now - segmentStartTime);
        if (delta.count() > 0) {
            accumulatedTime += delta;
        }
        segmentStartTime = now;
    }

    [[nodiscard]] SessionStats computeStats() const {
        const uint64_t completed = priorSegmentsChars + static_cast<uint64_t>(cursorIndex);
        SessionStats s = computeSessionStats(correctKeystrokes, totalKeystrokes, completed, elapsedMs());
        s.timestamp = cachedTimestamp;
        return s;
    }

    void loadSegment(std::string newText) {
        text = std::move(newText);
        codepoints = utf8::decodeAll(text);
        incorrectFlags.assign(codepoints.size(), 0u);
        cursorIndex = 0;
    }

    void autoSave(const SessionStats& finalStats) {
        if (!autoSaveEnabled || !autoSaveRepo) {
            return;
        }
        SessionData data{};
        data.timestamp = finalStats.timestamp;
        data.mode = std::string(toString(mode));
        data.totalChars = static_cast<int64_t>(finalStats.totalKeystrokes);
        data.correctChars = static_cast<int64_t>(finalStats.correctKeystrokes);
        data.durationMs = finalStats.duration.count();
        data.wpm = finalStats.wpm;
        data.wpmRaw = finalStats.wpmRaw;
        data.accuracy = finalStats.accuracy;

        const auto saved = autoSaveRepo->saveSession(data);
        if (saved) {
            log(LogLevel::Info, "Session auto-saved with ID: " + std::to_string(*saved));
        } else {
            log(LogLevel::Error, "Auto-save failed: " + saved.error().message);
        }
    }

    void finishSession() {
        flushTime();
        timingActive = false;
        state = EngineState::Idle;
        stopCause = StopCause::Finished;
        cachedTimestamp = currentUtcIsoTimestamp();
        const SessionStats finalStats = computeStats();
        log(LogLevel::Info, "Session completed");
        autoSave(finalStats);
        bus->emit(SegmentCompletedEvent{segmentIndex});
        bus->emit(FinishedEvent{finalStats});
        bus->emit(StoppedEvent{StopCause::Finished, finalStats});
    }

    bool handleSegmentEnd() {
        if (cursorIndex < codepoints.size()) {
            return false;
        }

        if (continuousSegments && contentProvider) {
            const size_t finishedIdx = segmentIndex;
            auto nextRes = contentProvider->nextChunk();
            if (nextRes && !nextRes->empty()) {
                priorSegmentsChars += static_cast<uint64_t>(codepoints.size());
                ++segmentIndex;
                loadSegment(std::move(*nextRes));
                bus->emit(SegmentCompletedEvent{finishedIdx});
                return false;
            }
        }

        finishSession();
        return true;
    }

    bool checkTimeout() {
        if (timeout.count() <= 0 || state != EngineState::Running) {
            return false;
        }
        flushTime();
        const auto limitMs = std::chrono::duration_cast<std::chrono::milliseconds>(timeout);
        if (accumulatedTime >= limitMs) {
            timingActive = false;
            state = EngineState::Idle;
            stopCause = StopCause::Timeout;
            cachedTimestamp = currentUtcIsoTimestamp();
            const SessionStats finalStats = computeStats();
            log(LogLevel::Warning, "Session timed out");
            autoSave(finalStats);
            bus->emit(TimeoutEvent{finalStats});
            bus->emit(StoppedEvent{StopCause::Timeout, finalStats});
            return true;
        }
        return false;
    }

    void resetSessionData() noexcept {
        text.clear();
        codepoints.clear();
        incorrectFlags.clear();
        cursorIndex = 0;
        segmentIndex = 0;
        priorSegmentsChars = 0;
        accumulatedTime = std::chrono::milliseconds{0};
        timingActive = false;
        cachedTimestamp.clear();
        correctKeystrokes = 0;
        totalKeystrokes = 0;
    }
};

// ── Engine Public API ────────────────────────────────────────────────────────

Engine::Engine(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl)) {}

Engine::~Engine() = default;
Engine::Engine(Engine&&) noexcept = default;
Engine& Engine::operator=(Engine&&) noexcept = default;

Result<Engine> Engine::create(EngineConfig config) {
    if (!config.contentProvider) {
        return makeError(ErrorCode::InvalidArgument, "EngineConfig::contentProvider must not be null");
    }

    auto impl = std::make_unique<Impl>();
    impl->mode = config.mode;
    impl->timeout = config.timeout;
    impl->timerStart = config.timerStart;
    impl->continuousSegments = config.continuousSegments;
    impl->contentProvider = std::move(config.contentProvider);
    impl->autoSaveRepo = std::move(config.autoSaveRepo);
    impl->autoSaveEnabled = config.autoSaveEnabled;
    impl->logger = std::move(config.logger);
    impl->clock = config.clock ? std::move(config.clock) : SteadyClock::instance();

    if (impl->logger) {
        impl->contentProvider->setLogger(impl->logger);
        if (impl->autoSaveRepo) {
            impl->autoSaveRepo->setLogger(impl->logger);
        }
    }

    return Engine(std::move(impl));
}

Result<void> Engine::start() {
    if (!m_impl) {
        return makeError(ErrorCode::InvalidState, "Engine is moved-from");
    }
    if (m_impl->state == EngineState::Running) {
        m_impl->log(LogLevel::Warning, "Engine::start: already running");
        return makeError(ErrorCode::AlreadyRunning, "Engine is already running");
    }
    if (!m_impl->contentProvider) {
        m_impl->state = EngineState::Error;
        m_impl->stopCause = StopCause::Error;
        const Error err{ErrorCode::EmptyContent, "No content provider attached"};
        m_impl->log(LogLevel::Error, err.message);
        m_impl->bus->emit(ErrorEvent{err});
        return std::unexpected(err);
    }

    auto chunkRes = m_impl->contentProvider->nextChunk();
    if (!chunkRes) {
        m_impl->state = EngineState::Error;
        m_impl->stopCause = StopCause::Error;
        m_impl->log(LogLevel::Error, "Engine::start: " + chunkRes.error().message);
        m_impl->bus->emit(ErrorEvent{chunkRes.error()});
        return std::unexpected(chunkRes.error());
    }
    if (chunkRes->empty()) {
        m_impl->state = EngineState::Error;
        m_impl->stopCause = StopCause::Error;
        const Error err{ErrorCode::EmptyContent, "Content provider returned empty text"};
        m_impl->log(LogLevel::Error, err.message);
        m_impl->bus->emit(ErrorEvent{err});
        return std::unexpected(err);
    }

    m_impl->resetSessionData();
    m_impl->loadSegment(std::move(*chunkRes));
    m_impl->state = EngineState::Running;
    m_impl->stopCause = StopCause::None;
    m_impl->cachedTimestamp = currentUtcIsoTimestamp();

    if (m_impl->timerStart == TimerStart::OnStart) {
        m_impl->segmentStartTime = m_impl->clock->now();
        m_impl->timingActive = true;
    }

    m_impl->log(LogLevel::Info, "Session started");
    m_impl->bus->emit(StartedEvent{});
    return {};
}

Result<void> Engine::stop() {
    if (!m_impl) {
        return makeError(ErrorCode::InvalidState, "Engine is moved-from");
    }
    if (m_impl->state != EngineState::Running && m_impl->state != EngineState::Paused) {
        if (m_impl->stopCause == StopCause::Finished || m_impl->stopCause == StopCause::Timeout) {
            return {};
        }
        m_impl->log(LogLevel::Warning, "Engine::stop: not running");
        return makeError(ErrorCode::NotRunning, "Engine is not running");
    }

    m_impl->flushTime();
    m_impl->timingActive = false;
    m_impl->state = EngineState::Idle;
    m_impl->stopCause = StopCause::User;
    m_impl->cachedTimestamp = currentUtcIsoTimestamp();
    const SessionStats finalStats = m_impl->computeStats();
    m_impl->log(LogLevel::Info, "Session stopped by user");
    m_impl->autoSave(finalStats);
    m_impl->bus->emit(StoppedEvent{StopCause::User, finalStats});
    return {};
}

Result<void> Engine::pause() {
    if (!m_impl) {
        return makeError(ErrorCode::InvalidState, "Engine is moved-from");
    }
    if (m_impl->state != EngineState::Running) {
        m_impl->log(LogLevel::Warning, "Engine::pause: not running");
        return makeError(ErrorCode::NotRunning, "Engine is not running");
    }

    m_impl->flushTime();
    m_impl->timingActive = false;
    m_impl->state = EngineState::Paused;
    m_impl->log(LogLevel::Info, "Session paused");
    m_impl->bus->emit(PausedEvent{});
    return {};
}

Result<void> Engine::resume() {
    if (!m_impl) {
        return makeError(ErrorCode::InvalidState, "Engine is moved-from");
    }
    if (m_impl->state != EngineState::Paused) {
        m_impl->log(LogLevel::Warning, "Engine::resume: not paused");
        return makeError(ErrorCode::NotRunning, "Engine is not paused");
    }

    m_impl->state = EngineState::Running;
    if (m_impl->timerStart == TimerStart::OnStart || m_impl->totalKeystrokes > 0) {
        m_impl->segmentStartTime = m_impl->clock->now();
        m_impl->timingActive = true;
    }
    m_impl->log(LogLevel::Info, "Session resumed");
    m_impl->bus->emit(ResumedEvent{});
    return {};
}

void Engine::reset() {
    if (!m_impl) return;
    m_impl->state = EngineState::Idle;
    m_impl->stopCause = StopCause::None;
    m_impl->resetSessionData();
    m_impl->log(LogLevel::Info, "Session reset");
}

void Engine::tick() {
    if (!m_impl || m_impl->state != EngineState::Running) return;
    m_impl->flushTime();
    (void)m_impl->checkTimeout();
}

void Engine::keyPress(char32_t codepoint) {
    if (!m_impl || m_impl->state != EngineState::Running) return;

    // Start clock on first keystroke if configured for OnFirstKey
    if (!m_impl->timingActive && m_impl->timerStart == TimerStart::OnFirstKey) {
        m_impl->segmentStartTime = m_impl->clock->now();
        m_impl->timingActive = true;
    }

    if (m_impl->checkTimeout()) return;
    if (m_impl->handleSegmentEnd()) return;

    const size_t idx = m_impl->cursorIndex;
    const char32_t expected = m_impl->codepoints[idx];
    const bool correct = (codepoint == expected);

    ++m_impl->totalKeystrokes;
    if (correct) {
        ++m_impl->correctKeystrokes;
    } else if (idx < m_impl->incorrectFlags.size()) {
        m_impl->incorrectFlags[idx] = 1u;
    }

    m_impl->bus->emit(KeystrokeEvent{
        .typed = codepoint,
        .expected = expected,
        .index = idx,
        .correct = correct,
    });

    if (m_impl->mode == EngineMode::Flow || correct) {
        ++m_impl->cursorIndex;
        (void)m_impl->handleSegmentEnd();
    }
}

void Engine::keyPress(char ch) {
    keyPress(static_cast<char32_t>(static_cast<unsigned char>(ch)));
}

void Engine::keyPressUtf8(std::string_view utf8Char) {
    if (utf8Char.empty()) return;
    size_t offset = 0;
    const char32_t cp = utf8::decodeNext(utf8Char, offset);
    if (cp != 0) {
        keyPress(cp);
    }
}

void Engine::backspacePress() {
    if (!m_impl || m_impl->state != EngineState::Running) return;
    if (m_impl->mode != EngineMode::Flow) return;
    if (m_impl->checkTimeout()) return;
    if (m_impl->cursorIndex == 0) return;

    --m_impl->cursorIndex;
    const size_t idx = m_impl->cursorIndex;
    bool erasedError = false;
    if (m_impl->totalKeystrokes > 0) {
        --m_impl->totalKeystrokes;
    }
    if (idx < m_impl->incorrectFlags.size() && m_impl->incorrectFlags[idx] != 0) {
        m_impl->incorrectFlags[idx] = 0u;
        erasedError = true;
    } else if (m_impl->correctKeystrokes > 0) {
        --m_impl->correctKeystrokes;
    }

    m_impl->bus->emit(BackspaceEvent{
        .newIndex = idx,
        .erasedError = erasedError,
    });
}

EngineState Engine::state() const noexcept { return m_impl ? m_impl->state : EngineState::Error; }
StopCause Engine::stopCause() const noexcept { return m_impl ? m_impl->stopCause : StopCause::Error; }

bool Engine::isRunning() const noexcept   { return m_impl && m_impl->state == EngineState::Running; }
bool Engine::isPaused() const noexcept    { return m_impl && m_impl->state == EngineState::Paused; }
bool Engine::isIdle() const noexcept      { return m_impl && m_impl->state == EngineState::Idle && m_impl->stopCause == StopCause::None; }
bool Engine::isError() const noexcept     { return m_impl && m_impl->state == EngineState::Error; }
bool Engine::isCompleted() const noexcept { return m_impl && m_impl->state == EngineState::Idle && m_impl->stopCause == StopCause::Finished; }
bool Engine::isTimedOut() const noexcept  { return m_impl && m_impl->state == EngineState::Idle && m_impl->stopCause == StopCause::Timeout; }
bool Engine::isStopped() const noexcept   { return m_impl && m_impl->state == EngineState::Idle && m_impl->stopCause == StopCause::User; }
bool Engine::wasStopped() const noexcept  { return m_impl && m_impl->stopCause == StopCause::User; }

SessionStats Engine::stats() const {
    if (!m_impl) return {};
    return m_impl->computeStats();
}

SnapshotView Engine::snapshotView() const {
    if (!m_impl) return {};
    const char32_t expected = (m_impl->cursorIndex < m_impl->codepoints.size())
        ? m_impl->codepoints[m_impl->cursorIndex]
        : 0;
    return SnapshotView{
        .text = m_impl->text,
        .codepoints = m_impl->codepoints,
        .incorrectFlags = m_impl->incorrectFlags,
        .cursorIndex = m_impl->cursorIndex,
        .expectedChar = expected,
        .stats = m_impl->computeStats(),
        .state = m_impl->state,
        .stopCause = m_impl->stopCause,
    };
}

Snapshot Engine::snapshot() const {
    if (!m_impl) return {};
    const auto v = snapshotView();
    return Snapshot{
        .text = std::string(v.text),
        .codepoints = std::vector<char32_t>(v.codepoints.begin(), v.codepoints.end()),
        .incorrectFlags = std::vector<uint8_t>(v.incorrectFlags.begin(), v.incorrectFlags.end()),
        .cursorIndex = v.cursorIndex,
        .expectedChar = v.expectedChar,
        .stats = v.stats,
        .state = v.state,
        .stopCause = v.stopCause,
    };
}

EngineMode Engine::mode() const noexcept { return m_impl ? m_impl->mode : EngineMode::Strict; }
void Engine::setMode(EngineMode mode) noexcept { if (m_impl) m_impl->mode = mode; }

std::chrono::seconds Engine::timeout() const noexcept { return m_impl ? m_impl->timeout : std::chrono::seconds{0}; }
void Engine::setTimeout(std::chrono::seconds timeout) noexcept { if (m_impl) m_impl->timeout = timeout; }

TimerStart Engine::timerStart() const noexcept { return m_impl ? m_impl->timerStart : TimerStart::OnStart; }
void Engine::setTimerStart(TimerStart ts) noexcept { if (m_impl) m_impl->timerStart = ts; }

bool Engine::continuousSegments() const noexcept { return m_impl && m_impl->continuousSegments; }
void Engine::setContinuousSegments(bool enabled) noexcept { if (m_impl) m_impl->continuousSegments = enabled; }

void Engine::setContentProvider(std::shared_ptr<IContentProvider> provider) {
    if (!m_impl) return;
    m_impl->contentProvider = std::move(provider);
    if (m_impl->contentProvider && m_impl->logger) {
        m_impl->contentProvider->setLogger(m_impl->logger);
    }
}

void Engine::setAutoSave(std::shared_ptr<IRepository> repo, bool enabled) {
    if (!m_impl) return;
    m_impl->autoSaveRepo = std::move(repo);
    m_impl->autoSaveEnabled = enabled;
    if (m_impl->autoSaveRepo && m_impl->logger) {
        m_impl->autoSaveRepo->setLogger(m_impl->logger);
    }
}

void Engine::setLogger(std::shared_ptr<ILogger> logger) {
    if (!m_impl) return;
    m_impl->logger = std::move(logger);
    if (m_impl->contentProvider) {
        m_impl->contentProvider->setLogger(m_impl->logger);
    }
    if (m_impl->autoSaveRepo) {
        m_impl->autoSaveRepo->setLogger(m_impl->logger);
    }
}

CallbackHandle Engine::onEvent(EventCallback callback) {
    if (!m_impl || !callback) {
        return {};
    }
    const uint64_t id = m_impl->bus->subscribe(std::move(callback));
    return CallbackHandle(m_impl->bus, id);
}

} // namespace typr
