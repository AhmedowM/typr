#pragma once

#include <typrpp.hpp>
#include <memory>

namespace typr {

class EngineBridge {
public:
    EngineBridge(typrpp::EngineMode mode, uint16_t timeout);
    ~EngineBridge() = default;

    EngineBridge(const EngineBridge&) = delete;
    EngineBridge& operator=(const EngineBridge&) = delete;
    EngineBridge(EngineBridge&&) = default;
    EngineBridge& operator=(EngineBridge&&) = default;

    void start();
    void stop();
    void reset();

    void keyPress(char key);
    void backspacePress();

    typrpp::Snapshot getSnapshot();
    typrpp::SessionStats stats();

    void setContentProvider(typrpp::ContentProvider provider);

    typrpp::Engine& engine() { return *m_engine; }
    const typrpp::Engine& engine() const { return *m_engine; }

private:
    std::unique_ptr<typrpp::Logger> m_logger;
    typrpp::ContentProvider m_provider;
    std::unique_ptr<typrpp::Engine> m_engine;
};

}
