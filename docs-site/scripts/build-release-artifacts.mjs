import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';

const REPO = 'AhmedowM/typr';
const PACKAGE_RE = /\.(tar\.gz|zip|deb|rpm)$/i;
const metaPath = join(process.cwd(), 'src', 'data', 'project-meta.json');
const outPath = join(process.cwd(), 'src', 'data', 'release-artifacts.json');

function classifyAsset(name) {
  const lower = name.toLowerCase();
  let os = 'Other';
  let arch = 'any';

  if (lower.includes('linux')) os = 'Linux';
  else if (lower.includes('darwin') || lower.includes('macos')) os = 'macOS';
  else if (lower.includes('windows') || lower.includes('win')) os = 'Windows';
  else if (lower.includes('wasm')) os = 'WebAssembly';

  if (lower.includes('universal2')) arch = 'universal2';
  else if (lower.includes('x86_64') || lower.includes('amd64') || lower.includes('x64')) arch = 'x64';
  else if (lower.includes('arm64') || lower.includes('aarch64')) arch = 'arm64';
  else if (lower.includes('wasm32')) arch = 'wasm32';

  let format = 'Archive';
  if (lower.endsWith('.deb')) format = 'DEB';
  else if (lower.endsWith('.rpm')) format = 'RPM';
  else if (lower.endsWith('.tar.gz')) format = 'tar.gz';
  else if (lower.endsWith('.zip')) format = 'zip';

  return { os, arch, format };
}

async function main() {
  let currentTag = null;
  if (existsSync(metaPath)) {
    currentTag = JSON.parse(readFileSync(metaPath, 'utf8')).tag || null;
  }

  const headers = {
    Accept: 'application/vnd.github+json',
    'User-Agent': 'typr-docs-site',
  };
  if (process.env.GITHUB_TOKEN) {
    headers.Authorization = `Bearer ${process.env.GITHUB_TOKEN}`;
  }

  let releases = [];
  try {
    const res = await fetch(`https://api.github.com/repos/${REPO}/releases?per_page=10`, { headers });
    if (res.ok) {
      releases = await res.json();
    } else {
      console.warn(`build-release-artifacts: GitHub API returned ${res.status}`);
    }
  } catch (err) {
    console.warn(`build-release-artifacts: fetch skipped (${err.message})`);
  }

  const published = (releases || []).filter(
    (r) => !r.draft && Array.isArray(r.assets) && r.assets.some((a) => PACKAGE_RE.test(a.name))
  );
  const chosen = (currentTag && published.find((r) => r.tag_name === currentTag)) || published[0] || null;

  const payload = {
    repo: REPO,
    tag: chosen ? chosen.tag_name : currentTag || 'v0.9.0',
    publishedAt: chosen ? chosen.published_at : null,
    releaseUrl: chosen ? chosen.html_url : `https://github.com/${REPO}/releases`,
    assets: chosen
      ? chosen.assets
          .filter((a) => PACKAGE_RE.test(a.name))
          .map((a) => ({
            name: a.name,
            size: a.size || 0,
            url: a.browser_download_url,
            ...classifyAsset(a.name),
          }))
      : [],
  };

  mkdirSync(dirname(outPath), { recursive: true });
  writeFileSync(outPath, `${JSON.stringify(payload, null, 2)}\n`, 'utf8');
  console.log(`build-release-artifacts: ${payload.assets.length} assets for ${payload.tag}`);
}

main();
