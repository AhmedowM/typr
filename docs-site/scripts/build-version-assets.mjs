import { execSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';

const siteRoot = process.cwd();
const repoRoot = resolve(siteRoot, '..');
const metaPath = join(siteRoot, 'src', 'data', 'project-meta.json');

function normalizeTag(raw) {
  const trimmed = (raw || '').trim();
  const m = trimmed.match(/^v?(\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?)$/);
  if (!m) return null;
  return { version: m[1], tag: `v${m[1]}` };
}

function resolveVersion() {
  if (process.env.TYPR_PROJECT_VERSION) {
    const parsed = normalizeTag(process.env.TYPR_PROJECT_VERSION);
    if (parsed) return { ...parsed, source: 'env' };
  }
  try {
    const gitTag = execSync('git describe --tags --abbrev=0', {
      cwd: repoRoot,
      stdio: ['ignore', 'pipe', 'ignore'],
      encoding: 'utf8',
    });
    const parsed = normalizeTag(gitTag);
    if (parsed) return { ...parsed, source: 'git' };
  } catch {
    // fallback below
  }
  const changelog = join(repoRoot, 'CHANGELOG.md');
  if (existsSync(changelog)) {
    const m = readFileSync(changelog, 'utf8').match(/^##\s+\[(\d+\.\d+\.\d+)\]/m);
    if (m) return { version: m[1], tag: `v${m[1]}`, source: 'CHANGELOG' };
  }
  return { version: '0.9.0', tag: 'v0.9.0', source: 'fallback' };
}

const resolved = resolveVersion();
mkdirSync(dirname(metaPath), { recursive: true });
writeFileSync(
  metaPath,
  `${JSON.stringify({ version: resolved.version, tag: resolved.tag, source: resolved.source }, null, 2)}\n`,
  'utf8'
);
console.log(`build-version-assets: ${resolved.tag} (${resolved.source})`);
