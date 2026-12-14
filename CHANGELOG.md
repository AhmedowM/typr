# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.9.0] - 2026-12-14

### Changed
- **Glaze JSON & JSONL Persistence (SQLite3 Removed)**:
  - Replaced SQLite3 amalgamation (`TYPR_ENABLE_SQLITE`, `TYPR_DOWNLOAD_CONTENT_DB`, `sqlite_content.cpp`, `sqlite_repository.cpp`) with **Glaze `v5.0.2`** (`EXCLUDE_FROM_ALL`, zero backward-compatibility shims).
  - Replaced `makeSqliteContentProvider` / `openSqliteRepository` with `makeJsonContentProvider`, `makeJsonStringContentProvider`, and `openJsonRepository` (`sessions.jsonl` append-only log + atomic `stats.json`), plus C ABI equivalents (`typr_content_from_json`, `typr_content_from_json_string`, `typr_repo_open_json`).
  - Bundled curated JSON content packs (`assets/content/words_en.json`, `assets/content/quotes_en.json`) while keeping `makeFileProvider` support for `.txt` files; removed runtime `.db` downloads from `typr_tui`.
  - Added `jsonContent`, `contentMode`, `contentLimit`, and `repoDir` support to Emscripten WASM bindings (`typr.wasm` reduced to ~322 KB).

### Added
- **Multi-Arch Release Matrix & Dry-Run Workflow**:
  - Added `.github/workflows/release-build.yml` and `.github/workflows/release-test.yml` (`workflow_dispatch` dry-run) covering `linux-x64` / `linux-arm64` (`.tar.gz`, `.deb`, `.rpm`), `macos-universal2` (`.tar.gz`), `windows-x64` / `windows-arm64` (`.zip`), `wasm32` (`typr-0.9.0-wasm32.zip`), and `lite-no-exceptions`.
  - Normalized `TYPR_PACKAGE_ARCH` in CPack so cross-compiled Windows ARM64 and macOS Universal2 packages are named distinctly.

## [0.8.0] - 2026-12-13

### Added
- **Challenge Rules & Weak-Key Drills (`libtypr` + C ABI + WASM)**:
  - `SessionRules` (`minWpm`, `minAccuracy`, `suddenDeath`) triggering `FinishReason::Failed` (`TYPR_FINISH_FAILED`).
  - `makeWeakKeyProvider()` (`typr_content_weak_keys`) prioritizing words with the user's weakest keys.
  - Lifetime `key_stats` persistence and `getBestWpmByMode()` (`typr_repo_record_key_stats`, `typr_repo_get_key_stats`, `typr_repo_clear_key_stats`, `typr_repo_get_best_wpm_by_mode`).
- **Emscripten WebAssembly Target (`src/wasm/`)**:
  - `embind` ES6 module (`typr.mjs` + `typr.wasm`, ~87 KB without SQLite / ~676 KB with SQLite `:memory:`) tested in Node.js (`tests/test_wasm.mjs`).
- **Settings Screen, Lifetime Analytics & Interactivity (`typr_tui`)**:
  - Zero-dependency `settings.ini` persistence (`SettingsStore`) and `--file` / `--version` / `--help` CLI flags.
  - Categorized **F4 Settings** screen (`behavior`, `content`, `challenge`, `appearance`, `data`) with `CaretStyle` (`block`/`underline`), live-stats & dim-chrome toggles, and `ConfidenceMode`.
  - Mouse-clickable 3-column header (`F1–F5`, `F6 <theme>`) and typing config pills, plus `Ctrl+P` Pause/Resume overlay.
  - **F3 Stats v2**: Personal Bests Matrix (`15s/30s/60s`, `10/25/50`) and lifetime QWERTY Keyboard Heatmap.
  - **F2 History v2**: Interactive mode filter pills (`all`, `time:15`, `time:30`, `time:60`, `words:25`, `quote`, `zen`).

### Changed
- Demoted internal utilities (`utf8.hpp`, `text_pipeline.hpp`, `stats_math.hpp`, `SteadyClock`, `makeError`, `emitLog`) out of `include/typr/` into `src/typr/`, and added `Word::displayCharUtf8At()` and `KeyStat::utf8()`.
- Replaced `SessionStats` inside `SnapshotView`/`Snapshot` with zero-allocation scalar `LiveMetrics`.
- Guarded structural `Engine` mutators (`setTestMode`, `setModifiers`, `setContentProvider`) when active and added `Engine::restart()` (`typr_engine_restart`).
- Replaced `std::map<char32_t, KeyStat>` with flat sorted storage and adopted C++20/23 `Overloaded`, `std::to_underlying`, `std::integral`, `<format>`, and `<ranges>`.
- Added amalgamation-safe SQLite3 `OMIT` flags and Release section garbage collection (`-ffunction-sections`/`-fdata-sections` + `--gc-sections`/`/OPT:REF`), reducing Release binary sizes by 20–48%.

### Fixed
- Added `/utf-8` for MSVC builds so UTF-8 string literals and `BigText` block glyphs compile identically across Clang, GCC, MSVC, and Emscripten.

## [0.7.0] - 2026-12-13

### Added
- **Unified Monorepo**: Merged `ctypr`, `cpptypr`, and `typr` into a single CMake project producing `typr` (`typr.dll` / `libtypr.so`) and `typr_tui` (`typr.exe` / `typr`).
- **C++23 Core Engine (`libtypr`)**:
  - Pure `std::expected<T, Error>` error handling with zero exceptions and `-fno-exceptions -fno-rtti` support (`TYPR_NO_EXCEPTIONS=ON`).
  - Word-based typing model (`Word { target, typed }`) with 5-state `CharState` (`Pending`, `Correct`, `Incorrect`, `Extra`, `Missed`), Space word-advance, and `backspaceWord()`.
  - Orthogonal test configuration: `TestMode` (`Time`, `Words`, `Quote` with `QuoteMeta` attribution, `Zen`), `StopOnError` (`Off`, `Letter`, `Word`), and `ConfidenceMode` (`Off`, `On`, `Max`).
  - Rich Monkeytype + Keybr telemetry: 4-way `CharStats`, per-second `TimelineSample` (net WPM, raw WPM, errors), WPM `consistency` %, and per-key `KeyStat` latency & accuracy.
  - Text pipeline (`normalizeText`, `tokenizeWords`, and seedable `WordGenerator` for `punctuation` and `numbers` modifiers).
  - Lightweight `LogSink` callback (`std::function<void(LogLevel, std::string_view)>`) with zero filesystem dependencies in core.
  - Pluggable ports (`IContentProvider`, `IRepository`, `IClock`) with built-in string/file/in-memory backends and optional stripped SQLite3 (`TYPR_ENABLE_SQLITE=ON/OFF`) with automatic schema migration.
- **Prefixed C11/C17 ABI (`include/typr.h`)**: Full `typr_*` / `Typr*` C interface compiled into `libtypr`, exposing word snapshots, orthogonal modes, telemetry arrays, and `TyprLogCallback`.
- **Redesigned Responsive TUI (`typr_tui`)**:
  - Monkeytype-instant entry launching directly onto a 3-line smooth-scrolling typing canvas (`< 3 ms` frame time).
  - Terminal-size-adaptive layout across Compact (`< 80×24`), Standard (`80×24`–`109×29`), and Wide (`>= 110×30`) tiers.
  - 5 built-in switchable themes (`Serika Dark`, `Catppuccin`, `Nord`, `Gruvbox`, `Terminal Native`).
  - High-resolution FTXUI Braille `Canvas` line graphs on both the Results dashboard (with `BigText` hero WPM/ACC and weakest keys) and Stats progression screen.

### Changed
- Replaced 8 legacy `is*()` boolean engine predicates with pure algebraic lifecycle enums (`EngineState` + `FinishReason`).
- Replaced `formatChunk()` with the `TextNormalizer` + `WordGenerator` pipeline.
- Replaced `ILogger` / `ConsoleLogger` / `FileLogger` inside `libtypr` with `LogSink`.
- Bounded `ContentSource` SQLite chunk sizes (`Sentences` limit `5`, `Quote` limit `1`, `Words` limit `60`) for instant startup and rendering.

### Fixed
- Eliminated 5+ second TUI input lag caused by loading 300 sentences into a naive per-character FTXUI `hflow` and flooding `Event::Custom` from a background thread.
- Eliminated cross-thread `Engine` data races by coalescing timer ticks onto the FTXUI main thread via `ScreenInteractive::Post`.
- Preserved static FTXUI linking when building `libtypr` as a Windows DLL (`BUILD_SHARED_LIBS=ON`).
