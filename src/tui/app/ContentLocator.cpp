#include "ContentLocator.hpp"
#include "Paths.hpp"

#include <filesystem>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace typr {

static std::filesystem::path exeDir() {
    std::vector<char> buf(4096);
#ifdef _WIN32
    GetModuleFileNameA(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
#else
    ssize_t len = readlink("/proc/self/exe", buf.data(), buf.size() - 1);
    if (len > 0) buf[static_cast<size_t>(len)] = '\0';
#endif
    return std::filesystem::path(buf.data()).parent_path();
}

ContentPaths ContentLocator::resolve() {
    auto check = [](const std::filesystem::path& dir) -> ContentPaths {
        auto q = dir / "quotes_en.json";
        auto w = dir / "words_en.json";
        std::error_code ec;
        if (std::filesystem::exists(q, ec) && std::filesystem::exists(w, ec)) {
            return {q, w, true};
        }
        return {q, w, false};
    };

    for (const auto& candidate : {
             Paths::contentDir(),
             exeDir() / "content",
             exeDir() / ".." / "share" / "typr" / "content",
             exeDir()}) {
        if (auto res = check(candidate); res.found) {
            return res;
        }
    }

    return {Paths::contentDir() / "quotes_en.json",
            Paths::contentDir() / "words_en.json",
            false};
}

} // namespace typr
