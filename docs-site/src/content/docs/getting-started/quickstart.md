---
title: Quickstart
description: Build typr from source, run the terminal trainer, or embed libtypr in C++23.
---

# Quickstart

## Build & Run the Terminal Trainer

```bash
git clone https://github.com/AhmedowM/typr.git
cd typr
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/bin/typr
```

Launch with a custom text file:

```bash
./build/bin/typr --file notes.txt
```

## Minimal C++23 Example

```cpp
#include <typr.hpp>
#include <cstdio>

int main() {
    auto provider = typr::makeStringProvider("hello world");
    if (!provider) return 1;

    typr::EngineConfig cfg{};
    cfg.testMode = typr::TestMode::words(2);
    cfg.contentProvider = std::move(*provider);

    auto engine = typr::Engine::create(std::move(cfg));
    if (!engine) return 1;

    if (!engine->start()) return 1;
    for (char ch : std::string_view("hello world")) {
        engine->keyPress(static_cast<char32_t>(ch));
    }

    auto stats = engine->stats();
    std::printf("WPM: %.1f | Accuracy: %.1f%%\n", stats.wpm, stats.accuracy);
    return 0;
}
```
