import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { extname, join, relative } from 'node:path';

const docsRoot = join(process.cwd(), 'src', 'content', 'docs');
const publicDir = join(process.cwd(), 'public');
const apiCatalogPath = join(process.cwd(), 'src', 'data', 'doxygen-api.json');

function parseFrontmatter(content) {
  const match = content.match(/^---\r?\n([\s\S]*?)\r?\n---\r?\n/);
  if (!match) return {};
  const fm = {};
  for (const line of match[1].split('\n')) {
    const colonIdx = line.indexOf(':');
    if (colonIdx > 0) {
      const key = line.slice(0, colonIdx).trim();
      let val = line.slice(colonIdx + 1).trim();
      if ((val.startsWith('"') && val.endsWith('"')) || (val.startsWith("'") && val.endsWith("'"))) {
        val = val.slice(1, -1);
      }
      fm[key] = val;
    }
  }
  return fm;
}

function stripMarkdown(md) {
  return md
    .replace(/^---\r?\n[\s\S]*?\r?\n---\r?\n/, '')
    .replace(/```[\w-]*\r?\n([\s\S]*?)```/g, '$1')
    .replace(/!\[[^\]]*\]\([^)]*\)/g, ' ')
    .replace(/\[([^\]]+)\]\([^)]*\)/g, '$1')
    .replace(/<[^>]+>/g, ' ')
    .replace(/^#{1,6}\s+/gm, '')
    .replace(/[*_~]/g, '')
    .replace(/`([^`]+)`/g, '$1')
    .replace(/\s+/g, ' ')
    .trim();
}

function collectMarkdownFiles(dir, out = []) {
  if (!existsSync(dir)) return out;
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, entry.name);
    if (entry.isDirectory()) collectMarkdownFiles(full, out);
    else if (extname(entry.name) === '.md') out.push(full);
  }
  return out;
}

const items = [];

for (const file of collectMarkdownFiles(docsRoot)) {
  const raw = readFileSync(file, 'utf8');
  const fm = parseFrontmatter(raw);
  const rel = relative(docsRoot, file).replace(/\\/g, '/').replace(/\.md$/, '');
  const slug = rel === 'index' ? '' : rel.replace(/\/index$/, '');
  items.push({
    title: fm.title || slug || 'Documentation',
    description: fm.description || '',
    section: slug.split('/')[0] || 'docs',
    href: slug ? `/${slug}` : '/docs',
    body: stripMarkdown(raw).slice(0, 1800),
  });
}

if (existsSync(apiCatalogPath)) {
  const catalog = JSON.parse(readFileSync(apiCatalogPath, 'utf8'));
  for (const comp of catalog.compounds || []) {
    items.push({
      title: comp.name,
      description: comp.brief || `${comp.kind} reference`,
      section: 'api',
      href: `/reference/api/${comp.id}`,
      body: `${comp.name} ${comp.brief} ${(comp.members || []).map((m) => m.name).join(' ')}`.slice(0, 1200),
    });
  }
}

mkdirSync(publicDir, { recursive: true });
writeFileSync(join(publicDir, 'search-index.json'), `${JSON.stringify(items, null, 2)}\n`, 'utf8');
console.log(`build-search-index: indexed ${items.length} entries`);
