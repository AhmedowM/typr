import assert from "node:assert/strict";
import path from "node:path";
import { pathToFileURL } from "node:url";

const wasmModulePath = process.argv[2] || path.resolve("build-wasm/bin/typr.mjs");
const { default: createTyprModule } = await import(pathToFileURL(wasmModulePath).href);

const typr = await createTyprModule();

// 1. Version
const ver = typr.version();
console.log("WASM libtypr version:", ver);
assert.ok(ver.length > 0);

// 2. Quote mode with metadata, extra char, backspace, and auto-completion
const engine = new typr.TyprEngine({
  mode: "quote",
  text: "hello wasm",
  quoteSource: "Browser Test",
  quoteAuthor: "typr",
});
assert.equal(engine.isValid(), true);
assert.equal(engine.state(), "idle");
assert.equal(engine.start().ok, true);
assert.equal(engine.state(), "ready");

for (const ch of "hellox") engine.keyPress(ch);
assert.equal(engine.state(), "running");

const mid = engine.snapshot();
assert.equal(mid.words.length, 2);
assert.equal(mid.words[0].typed, "hellox");
assert.equal(mid.words[0].charStates[5], "extra");
assert.equal(mid.quote.source, "Browser Test");
assert.equal(mid.quote.author, "typr");

engine.backspace();
engine.keyPress(" ");
for (const ch of "wasm") engine.keyPress(ch);

assert.equal(engine.state(), "finished");
assert.equal(engine.finishReason(), "completed");
const stats = engine.stats();
assert.equal(stats.chars.correct, 10);
assert.ok(stats.keyStats.length > 0);
engine.delete();

// 3. Sudden death challenge rule
const sd = new typr.TyprEngine({
  mode: "words",
  wordCount: 2,
  text: "fast typing",
  suddenDeath: true,
});
assert.equal(sd.start().ok, true);
sd.keyPress("f");
sd.keyPress("z"); // wrong -> fails immediately
assert.equal(sd.state(), "finished");
assert.equal(sd.finishReason(), "failed");
sd.delete();

// 4. Zen mode
const zen = new typr.TyprEngine({ mode: "zen" });
assert.equal(zen.start().ok, true);
for (const ch of "free flow") zen.keyPress(ch);
assert.equal(zen.stop().ok, true);
assert.equal(zen.finishReason(), "stopped");
zen.delete();

// 5. Glaze JSON content pack string
const jsonPack = new typr.TyprEngine({
  mode: "words",
  wordCount: 2,
  contentMode: "common_words",
  contentLimit: 2,
  jsonContent: JSON.stringify({ language: "en", words: ["alpha", "beta", "gamma"] }),
});
assert.equal(jsonPack.start().ok, true);
const jsonSnap = jsonPack.snapshot();
assert.equal(jsonSnap.words.length, 2);
assert.equal(jsonSnap.words[0].target, "alpha");
assert.equal(jsonSnap.words[1].target, "beta");
jsonPack.delete();

console.log("typr_test_wasm: ALL PASSED");
