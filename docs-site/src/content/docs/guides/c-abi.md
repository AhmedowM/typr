---
title: C11 ABI
description: Embedding libtypr from C or FFI languages via include/typr.h.
---

# C11 ABI Guide

`include/typr.h` exports a stable `typr_*` / `Typr*` C ABI directly from `libtypr`, suitable for C projects, Rust (`bindgen`/FFI), Go (`cgo`), or Python (`ctypes`).

## Minimal C11 Example

```c
#include <typr.h>
#include <stdio.h>

int main(void) {
    TyprContentProvider* prov = typr_content_from_string("clean c api");
    TyprEngineConfig cfg = {0};
    cfg.test_mode.kind = TYPR_TEST_WORDS;
    cfg.test_mode.word_count = 3;
    cfg.content_provider = prov;

    TyprEngine* engine = typr_engine_create(&cfg);
    if (!engine) {
        fprintf(stderr, "Error: %s\n", typr_last_error());
        typr_content_destroy(prov);
        return 1;
    }

    typr_engine_start(engine);
    const char* input = "clean c api";
    for (size_t i = 0; input[i] != '\0'; ++i) {
        typr_engine_key_press(engine, (uint32_t)input[i]);
    }

    TyprSessionStats stats = typr_engine_get_stats(engine);
    printf("WPM: %.1f | Acc: %.1f%%\n", stats.wpm, stats.accuracy);

    typr_engine_destroy(engine);
    typr_content_destroy(prov);
    return 0;
}
```
