# typr

Word-based typing engine library (`libtypr`, C++23 core + prefixed C11/C17 ABI) and minimalist Monkeytype-inspired terminal typing trainer (`typr`).

## Highlights

- **Single unified library (`typr::typr` → `typr.dll` / `libtypr.so`)**:
  - **C++23 Core API** (`#include <typr.hpp>`): pure `std::expected<T, Error>`, zero exceptions/RTTI (`-fno-exceptions -fno-rtti` verified), PIMPL ABI isolation, algebraic lifecycle (`Idle` → `Ready` → `Running` → `Paused` → `Finished` / `Error`).
  - **Prefixed C11/C17 ABI** (`#include <typr.h>`): stable `typr_*` / `Typr*` symbols compiled into the same binary.
  - **Word-Based Engine**: Monkeytype-grade `Word { target, typed }` evaluation (`Correct` / `Incorrect` / `Extra` / `Missed`), Space word-advance, `backspaceWord()`, orthogonal `TestMode` (`Time` / `Words` / `Quote` / `Zen`), `StopOnError` (`Off` / `Letter` / `Word`), `ConfidenceMode` (`Off` / `On` / `Max`), and seedable `TextNormalizer` + `WordGenerator` (`punctuation`, `numbers`).
  - **Rich Telemetry**: 4-way `CharStats`, per-second `TimelineSample` (net WPM, raw WPM, errors), WPM `consistency` %, and Keybr-style per-key `KeyStat` latency & accuracy.
  - **Pluggable Ports**: `IContentProvider` (string, file, optional stripped SQLite3), `IRepository` (in-memory, optional SQLite3 with automatic schema migration), `IClock`, and lightweight `LogSink` callback.
- **Minimalist Responsive TUI (`typr_tui` → `typr.exe` / `typr`)**:
  - **Monkeytype-instant launch**: opens directly onto the ready 3-line smooth-scrolling typing canvas (`< 3 ms` frame time, ~340+ FPS even in Debug).
  - **Adaptive terminal layout**: automatically adjusts across Compact (`< 80×24`), Standard (`80×24`–`109×29`), and Wide (`>= 110×30`) terminals.
  - **5 built-in themes**: `Serika Dark`, `Catppuccin Mocha`, `Nord`, `Gruvbox`, and `Terminal Native` (`F5` to cycle).
  - **Braille WPM Graphs**: high-resolution FTXUI Braille `Canvas` plotting Net WPM, Raw WPM, and error markers on both the **Results** dashboard (with `BigText` hero WPM/ACC & weakest keys) and **Stats** progression screen.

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

| Key | Action |
|---|---|
| *Any letter* | Start typing immediately (`Ready` → `Running`) |
| `Tab` | Instant restart (new words) |
| `Ctrl+W` | Delete active word (`backspaceWord`) |
| `Esc` | Restart / stop Zen session / quit |
| `F1` – `F4` | Switch tabs (`Type` / `History` / `Stats` / `Info`) |
| `F5` | Cycle theme (`Serika Dark`, `Catppuccin`, `Nord`, `Gruvbox`, `Native`) |
| `F6` | Cycle content source (`common` / `random` / `sentences`) |
| `Alt+M` | Cycle test mode (`time` / `words` / `quote` / `zen`) |
| `Alt+V` | Cycle duration (`15`/`30`/`60`) or word count (`10`/`25`/`50`) |
| `Alt+E` | Cycle stop-on-error (`off` / `letter` / `word`) |
| `Alt+P` / `Alt+N` | Toggle punctuation / numbers modifiers |

## Layout

```text
include/
  typr.hpp               — C++23 umbrella header
  typr.h                 — Prefixed extern "C" ABI header
  typr/                  — Modular public headers (engine, snapshot, stats, event,
                           text_pipeline, content, repository, log, clock, utf8, error)
src/
  typr/                  — libtypr C++23 implementation + C ABI + optional SQLite backends
  tui/                   — Responsive FTXUI terminal application (typr_tui)
tests/                   — C++23 core, C ABI, and SQLite unit tests
examples/                — Standalone C usage example
tools/content-db/        — Python pipeline for generating sentences.db and words.db
```

## License

See [LICENSE](LICENSE).
