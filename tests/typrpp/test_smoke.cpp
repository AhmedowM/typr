#include <typrpp.hpp>

int main()
{
    {
        typrpp::Logger log(typrpp::LogLevel::Info, true);
        log.log(typrpp::LogLevel::Info, "smoke test");
    }

    {
        typrpp::Logger log1(typrpp::LogLevel::Debug, false);
        typrpp::Logger log2(std::move(log1));
        typrpp::Logger log3(typrpp::LogLevel::Error, true);
        log3 = std::move(log2);
    }

    return 0;
}
