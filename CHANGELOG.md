# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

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
