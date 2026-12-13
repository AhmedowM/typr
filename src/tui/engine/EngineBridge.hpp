#pragma once

#include <typr.hpp>

#include <chrono>
#include <memory>
#include <string_view>

namespace typr {

class EngineBridge {
public:
    EngineBridge(EngineMode mode, std::chrono::seconds timeout);
    ~EngineBridge() = default;

    EngineBridge(const EngineBridge&) = delete;
    EngineBridge& operator=(const EngineBridge&) = delete;
    EngineBridge(EngineBridge&&) = default;
    EngineBridge& operator=(EngineBridge&&) = default;

    void start();
    void stop();
    void reset();

    void keyPress(char key);
    void keyPressUtf8(std::string_view utf8Char);
    void backspacePress();

    Snapshot getSnapshot() const;
    SessionStats stats() const;

    void setContentProvider(std::shared_ptr<IContentProvider> provider);

    Engine& engine() { return *m_engine; }
    const Engine& engine() const { return *m_engine; }

private:
    std::shared_ptr<Logger> m_logger;
    std::unique_ptr<Engine> m_engine;
};

} // namespace typr
