---
title: Architecture
description: Hexagonal ports-and-adapters design of libtypr.
---

# Architecture

`libtypr` is organized around a pure C++23 core with PIMPL ABI isolation:

- **Public Surface (`include/`)**: `typr.hpp`, `typr/*.hpp`, and `typr.h`. Zero third-party headers (`glaze`, `ftxui`) leak into public headers.
- **Engine (`src/typr/engine.cpp`)**: Word-based `Word { target, typed }` state machine with orthogonal `TestMode` (`Time`, `Words`, `Quote`, `Zen`), `StopOnError`, `ConfidenceMode`, `SessionRules`, per-second `TimelineSample`, and `KeyStat` latency telemetry.
- **Ports (`IContentProvider`, `IRepository`, `IClock`)**: Clean seams enabling offline JSON packs, plain `.txt` files, append-only `sessions.jsonl` + atomic `stats.json`, and custom browser/embedded adapters without networking inside `libtypr`.
