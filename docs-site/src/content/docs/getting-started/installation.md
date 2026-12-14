---
title: Installation
description: Install prebuilt typr packages or configure CMake build options.
---

# Installation

## Prebuilt Packages

Download archives and native packages from the [Downloads](/download) page:

- **Linux (`x64` / `arm64`)**: `.tar.gz`, `.deb`, `.rpm`
- **macOS (`universal2`)**: `.tar.gz` (`arm64` + `x86_64`)
- **Windows (`x64` / `arm64`)**: `.zip`
- **WebAssembly (`wasm32`)**: `typr.mjs` + `typr.wasm` + `content/*.json`

## CMake Build Options

| Option | Default | Description |
| :--- | :--- | :--- |
| `BUILD_SHARED_LIBS` | `ON` | Build `libtypr` as a shared library (`OFF` for WASM) |
| `TYPR_BUILD_LIBRARIES` | `ON` | Build `typr` C++23/C11 core library |
| `TYPR_BUILD_TUI` | `ON` | Build `typr` FTXUI terminal executable |
| `TYPR_BUILD_WASM` | `OFF` (`ON` in Emscripten) | Build `typr.mjs` + `typr.wasm` |
| `TYPR_NO_EXCEPTIONS` | `OFF` | Compile with `-fno-exceptions -fno-rtti` (`/EHs-c- /GR-`) |
| `TYPR_BUILD_TESTS` | `ON` (top-level) | Build unit tests (`ctest`) |
| `TYPR_BUILD_DOCS` | `OFF` | Enable Doxygen `doc` and `doc-check` targets |

## Lite / Embedded Build

```bash
cmake -B build-lite -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=OFF \
  -DTYPR_BUILD_TUI=OFF \
  -DTYPR_NO_EXCEPTIONS=ON
cmake --build build-lite --parallel
ctest --test-dir build-lite --output-on-failure
```
