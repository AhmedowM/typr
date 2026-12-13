#include "EngineBridge.hpp"
#include "ContentSource.hpp"

namespace typr {

EngineBridge::EngineBridge(TestMode mode, StopOnError stopOnError) {
    EngineConfig cfg{};
    cfg.testMode = mode;
    cfg.stopOnError = stopOnError;
    cfg.confidenceMode = ConfidenceMode::Off;
    cfg.contentProvider = ContentSource::makeProvider();

    auto res = Engine::create(std::move(cfg));
    if (res) {
        m_engine = std::make_unique<Engine>(std::move(*res));
    }
}

void EngineBridge::start() {
    if (m_engine) {
        [[maybe_unused]] auto res = m_engine->start();
    }
}

void EngineBridge::stop() {
    if (m_engine) {
        [[maybe_unused]] auto res = m_engine->stop();
    }
}

void EngineBridge::reset() {
    if (m_engine) {
        m_engine->reset();
    }
}

void EngineBridge::keyPress(char key) {
    if (m_engine) {
        m_engine->keyPress(key);
    }
}

void EngineBridge::keyPressUtf8(std::string_view utf8Char) {
    if (m_engine) {
        m_engine->keyPressUtf8(utf8Char);
    }
}

void EngineBridge::backspacePress() {
    if (m_engine) {
        m_engine->backspacePress();
    }
}

void EngineBridge::backspaceWord() {
    if (m_engine) {
        m_engine->backspaceWord();
    }
}

Snapshot EngineBridge::getSnapshot() const {
    return m_engine ? m_engine->snapshot() : Snapshot{};
}

SessionStats EngineBridge::stats() const {
    return m_engine ? m_engine->stats() : SessionStats{};
}

void EngineBridge::setContentProvider(std::shared_ptr<IContentProvider> provider) {
    if (m_engine) {
        [[maybe_unused]] auto res = m_engine->setContentProvider(std::move(provider));
    }
}

} // namespace typr
