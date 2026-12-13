#include <typr/clock.hpp>

#include <memory>

namespace typr::detail {

namespace {
class SteadyClock final : public IClock {
public:
    [[nodiscard]] TimePoint now() const noexcept override {
        return std::chrono::steady_clock::now();
    }
};
} // namespace

std::shared_ptr<IClock> makeSteadyClock() {
    static auto instance = std::make_shared<SteadyClock>();
    return instance;
}

} // namespace typr::detail
