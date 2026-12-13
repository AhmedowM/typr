#pragma once

#include <typr.hpp>

#include <chrono>
#include <memory>
#include <string_view>

namespace typr {

class EngineBridge {
public:
    EngineBridge(
        TestMode mode = TestMode::time(std::chrono::seconds{30}),
        StopOnError stopOnError = StopOnError::Off);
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
    void backspaceWord();

    Snapshot getSnapshot() const;
    SessionStats stats() const;

    void setContentProvider(std::shared_ptr<IContentProvider> provider);

    Engine& engine() { return *m_engine; }
    const Engine& engine() const { return *m_engine; }

private:
    std::unique_ptr<Engine> m_engine;
};

} // namespace typr
