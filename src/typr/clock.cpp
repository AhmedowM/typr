#include <typr/clock.hpp>

namespace typr {

std::shared_ptr<IClock> SteadyClock::instance() {
    static const auto kDefaultClock = std::make_shared<SteadyClock>();
    return kDefaultClock;
}

} // namespace typr
