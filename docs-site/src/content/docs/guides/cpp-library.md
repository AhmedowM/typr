---
title: C++23 Library
description: Using typr::Engine, JSON content packs, JSONL persistence, and Challenge Rules.
---

# C++23 Library Guide

Include `<typr.hpp>` and link against `typr::typr`.

## Error Handling Without Exceptions

Every fallible operation returns `typr::Result<T>` (`std::expected<T, typr::Error>`). `libtypr` compiles cleanly with `-fno-exceptions -fno-rtti`.

## Content Providers

- `typr::makeStringProvider(text, quoteMeta)` — in-memory UTF-8 text or quote.
- `typr::makeFileProvider(filepath, query)` — plain `.txt` files.
- `typr::makeJsonContentProvider(jsonPath, query)` — curated `.json` word/quote packs (powered by Glaze).
- `typr::makeJsonStringContentProvider(jsonText, query)` — in-memory JSON packs (ideal for WASM/networked hosts).
- `typr::makeWeakKeyProvider(base, targetKeys)` — prioritizes words containing weak codepoints.

## JSONL + JSON Repository

`typr::openJsonRepository(dirPath)` persists completed sessions in append-only `sessions.jsonl` and lifetime per-key analytics in atomic `stats.json`. For ephemeral runs or tests, use `typr::makeMemoryRepository()`.

## Challenge Rules (`SessionRules`)

Configure `cfg.rules` on `typr::EngineConfig`:
- `minWpm`: fails session if net WPM drops below threshold after the 3-second grace period.
- `minAccuracy`: fails session if accuracy drops below threshold after 5 keystrokes.
- `suddenDeath`: fails immediately on the first incorrect keystroke.
