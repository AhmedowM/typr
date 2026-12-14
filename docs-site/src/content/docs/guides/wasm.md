---
title: WebAssembly
description: Building and running typr.mjs + typr.wasm in browsers and Node.js.
---

# WebAssembly Guide

`typr` compiles via Emscripten (`src/wasm/bindings.cpp`) to an ES6 `embind` module (`typr.mjs` + `typr.wasm`, ~322 KB).

## Building with Emscripten

```bash
emcmake cmake -B build-wasm -DCMAKE_BUILD_TYPE=Release
cmake --build build-wasm --parallel
node tests/test_wasm.mjs build-wasm/bin/typr.mjs
```

## JavaScript Usage

```js
import createTyprModule from './typr.mjs';

const typr = await createTyprModule();
const engine = new typr.TyprEngine({
  mode: 'words',
  wordCount: 2,
  contentMode: 'common_words',
  contentLimit: 2,
  jsonContent: JSON.stringify({ language: 'en', words: ['alpha', 'beta', 'gamma'] }),
});

engine.start();
for (const ch of 'alpha beta') {
  engine.keyPress(ch);
}

console.log(engine.stats());
engine.delete();
```
