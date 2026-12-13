# typr

Word-based typing engine library (`libtypr`, C++23 core + prefixed C11/C17 ABI) and FTXUI terminal typing trainer (`typr`).

## Screenshots

| | | |
|:---:|:---:|:---:|
| ![main](assets/main_screen.png) | ![typing](assets/typing.png) | ![results](assets/session_results.png) |
| Main menu | Typing session | Session results |

| | |
|:---:|:---:|
| ![history](assets/history.png) | ![about](assets/about.png) |
| Session history | Version info |

## Architecture

`typr` is a unified monorepo producing:
- **`typr` (`typr::typr`)** → `typr.dll` / `libtypr.so` (or static `.lib`/`.a`):
  - **C++23 Core API** (`#include <typr.hpp>`): pure `std::expected<T, Error>`, zero exceptions/RTTI (`-fno-exceptions -fno-rtti` ready), PIMPL ABI isolation, algebraic lifecycle (`Idle` → `Ready` → `Running` → `Paused` → `Finished` / `Error`).
  - **Prefixed C11/C17 ABI** (`#include <typr.h>`): stable `typr_*` / `Typr*` symbols compiled into the same library.
  - **Word-Based Engine**: Monkeytype-grade `Word { target, typed }` evaluation (`Correct` / `Incorrect` / `Extra` / `Missed`), Space word-advance, `backspaceWord()` (`Ctrl+W`), orthogonal `TestMode` (`Time` / `Words` / `Quote` / `Zen`), `StopOnError` (`Off` / `Letter` / `Word`), `ConfidenceMode` (`Off` / `On` / `Max`), and seedable `TextNormalizer` + `WordGenerator` (`punctuation`, `numbers`).
  - **Rich Telemetry**: 4-way `CharStats`, per-second `TimelineSample` (WPM / raw WPM / errors), WPM `consistency` %, and Keybr-style per-key `KeyStat` latency & accuracy.
  - **Pluggable Ports**: `IContentProvider` (string, file, optional stripped SQLite3), `IRepository` (in-memory, optional SQLite3 with auto-migration), `IClock`, and lightweight `LogSink` callback.
- **`typr_tui`** → `typr.exe` / `typr`: FTXUI terminal typing trainer built on `typr::typr`.

## Requirements

- CMake >= 3.25
- C++23 compiler: Clang 18+, GCC 14+, or MSVC 2022 17.12+
- Internet on first configure (fetches FTXUI and stripped SQLite amalgamation unless disabled)

## Build

### Full Desktop Build (Library + TUI + Tests + Examples)

```sh
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/bin/typr
```

### Lite / Embedded / WASM-Ready Library Build (No Exceptions, No RTTI, No SQLite, No TUI)

```sh
cmake -B build-lite -G Ninja \
  -DTYPR_BUILD_TUI=OFF \
  -DTYPR_ENABLE_SQLITE=OFF \
  -DTYPR_NO_EXCEPTIONS=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-lite
ctest --test-dir build-lite --output-on-failure
```

## TUI Controls

| Key           | Action                                   |
|---------------|------------------------------------------|
| Space / Enter | Start session (when idle)                |
| Ctrl+T        | Cycle test mode (`Time`/`Words`/`Quote`/`Zen`) |
| Ctrl+S        | Cycle stop-on-error (`Off`/`Letter`/`Word`) |
| Ctrl+P / N    | Toggle punctuation / numbers modifiers   |
| Ctrl+W        | Delete active word (`backspaceWord`)     |
| Ctrl+R / N    | Restart / next session (results screen)  |
| Escape        | Abort / back to menu                     |
| Ctrl+G / Q    | Menu / quit                              |

## Layout

```text
include/
  typr.hpp               — C++23 umbrella header
  typr.h                 — Prefixed extern "C" ABI header
  typr/                  — Modular public headers (engine, snapshot, stats, event, text_pipeline, content, repository, log, clock, utf8, error)
src/
  typr/                  — libtypr C++23 implementation + C ABI + optional SQLite backends
  tui/                   — FTXUI terminal application (typr_tui)
tests/                   — C++23 core, C ABI, and SQLite unit tests
examples/                — Standalone C usage example
```
