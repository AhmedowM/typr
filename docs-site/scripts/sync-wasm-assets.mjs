import { copyFileSync, existsSync, mkdirSync, readdirSync } from 'node:fs';
import { join, resolve } from 'node:path';

const siteRoot = process.cwd();
const repoRoot = resolve(siteRoot, '..');
const wasmBinDir = join(repoRoot, 'build-wasm', 'bin');
const contentSrcDir = join(repoRoot, 'assets', 'content');
const outDir = join(siteRoot, 'public', 'wasm');
const outContentDir = join(outDir, 'content');

mkdirSync(outContentDir, { recursive: true });

let copiedWasm = 0;
for (const file of ['typr.mjs', 'typr.wasm']) {
  const src = join(wasmBinDir, file);
  if (existsSync(src)) {
    copyFileSync(src, join(outDir, file));
    copiedWasm++;
  }
}

let copiedContent = 0;
if (existsSync(contentSrcDir)) {
  for (const file of readdirSync(contentSrcDir)) {
    if (file.endsWith('.json')) {
      copyFileSync(join(contentSrcDir, file), join(outContentDir, file));
      copiedContent++;
    }
  }
}

console.log(`sync-wasm-assets: ${copiedWasm}/2 wasm binaries, ${copiedContent} content packs`);
