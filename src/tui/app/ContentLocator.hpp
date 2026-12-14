#pragma once

#include <filesystem>

namespace typr {

struct ContentPaths {
    std::filesystem::path quotesJson;
    std::filesystem::path wordsJson;
    bool found = false;
};

struct ContentLocator {
    /// Resolve JSON content pack paths by priority:
    ///   1. userDataDir() / "content"
    ///   2. exeDir() / "content"
    ///   3. exeDir() / "../share/typr/content"
    ///   4. exeDir()
    static ContentPaths resolve();
};

} // namespace typr
