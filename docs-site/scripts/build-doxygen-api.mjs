/**
 * Parse Doxygen XML into src/data/doxygen-api.json.
 * Reads ../build/docs/docs/xml (or DOXYGEN_XML_DIR) and emits a clean JSON catalog
 * of public C++23 compounds (classes, structs, enums) and C11 ABI functions.
 */
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join, resolve } from 'node:path';

const xmlRoot = resolve(process.cwd(), process.env.DOXYGEN_XML_DIR || '../build/docs/docs/xml');
const outputDir = join(process.cwd(), 'src', 'data');
const outputFile = join(outputDir, 'doxygen-api.json');

function decode(value = '') {
  return value
    .replace(/<!\[CDATA\[([\s\S]*?)\]\]>/g, '$1')
    .replace(/&lt;/g, '<')
    .replace(/&gt;/g, '>')
    .replace(/&quot;/g, '"')
    .replace(/&apos;/g, "'")
    .replace(/&amp;/g, '&');
}

function stripInlineXml(xml = '') {
  return decode(
    xml
      .replace(/<(?:para|linebreak|listitem|row|entry)\b[^>]*\/?>/gi, ' ')
      .replace(/<\/(?:para|listitem|row|entry)>/gi, ' ')
      .replace(/<[^>]+>/g, '')
  )
    .replace(/\s+([,.;:!?])/g, '$1')
    .replace(/\(\s+/g, '(')
    .replace(/\s+\)/g, ')')
    .replace(/<\s+/g, '<')
    .replace(/\s+>/g, '>')
    .replace(/\s+/g, ' ')
    .trim();
}

function extractDirectTag(xml, tag) {
  const selfClosing = new RegExp(`<${tag}\\b[^>]*\\/>`, 'i');
  const openRe = new RegExp(`<${tag}\\b[^>]*>([\\s\\S]*?)<\\/${tag}>`, 'i');
  const m = xml.match(openRe);
  if (!m) return '';
  // Ensure we didn't skip past a self-closing tag with the same name
  const idx = m.index ?? 0;
  const before = xml.slice(0, idx);
  if (selfClosing.test(before)) return '';
  return m[1];
}

function extractAllTags(xml, tag) {
  const re = new RegExp(`<${tag}\\b[^>]*>([\\s\\S]*?)<\\/${tag}>`, 'gi');
  return [...xml.matchAll(re)].map((m) => m[0]);
}

function parseDetailed(detailedXml) {
  if (!detailedXml) return { prose: '', returns: '', paramDocs: [] };

  const returnsMatch = detailedXml.match(/<simplesect\b[^>]*kind="return"[^>]*>([\s\S]*?)<\/simplesect>/i);
  const returns = returnsMatch ? stripInlineXml(returnsMatch[1]) : '';

  const paramDocs = [];
  for (const itemXml of extractAllTags(detailedXml, 'parameteritem')) {
    const name = stripInlineXml(extractDirectTag(itemXml, 'parametername'));
    const desc = stripInlineXml(extractDirectTag(itemXml, 'parameterdescription'));
    if (name || desc) paramDocs.push({ name, desc });
  }

  const proseOnly = detailedXml
    .replace(/<parameterlist\b[\s\S]*?<\/parameterlist>/gi, '')
    .replace(/<simplesect\b[^>]*kind="(?:return|see|retval)"[^>]*>[\s\S]*?<\/simplesect>/gi, '');

  return {
    prose: stripInlineXml(proseOnly),
    returns,
    paramDocs,
  };
}

function parseParams(memberXml) {
  return extractAllTags(memberXml, 'param').map((pXml) => ({
    type: stripInlineXml(extractDirectTag(pXml, 'type')),
    name: stripInlineXml(extractDirectTag(pXml, 'declname') || extractDirectTag(pXml, 'defname')),
    defval: stripInlineXml(extractDirectTag(pXml, 'defval')),
  }));
}

function parseMember(memberXml) {
  const kindMatch = memberXml.match(/\bkind="([^"]+)"/);
  const idMatch = memberXml.match(/\bid="([^"]+)"/);
  const protMatch = memberXml.match(/\bprot="([^"]+)"/);
  const kind = kindMatch ? kindMatch[1] : 'unknown';
  const prot = protMatch ? protMatch[1] : 'public';
  if (prot === 'private' || prot === 'protected') return null;
  if (kind === 'typedef' || kind === 'friend') return null;

  const name = stripInlineXml(extractDirectTag(memberXml, 'name'));
  if (!name) return null;

  const type = stripInlineXml(extractDirectTag(memberXml, 'type'));
  const argsstring = stripInlineXml(extractDirectTag(memberXml, 'argsstring'));
  const brief = stripInlineXml(extractDirectTag(memberXml, 'briefdescription'));
  const detailedParsed = parseDetailed(extractDirectTag(memberXml, 'detaileddescription'));
  const params = parseParams(memberXml);

  const enumvalues =
    kind === 'enum'
      ? extractAllTags(memberXml, 'enumvalue').map((eXml) => ({
          name: stripInlineXml(extractDirectTag(eXml, 'name')),
          initializer: stripInlineXml(extractDirectTag(eXml, 'initializer')),
          brief: stripInlineXml(extractDirectTag(eXml, 'briefdescription')),
        }))
      : [];

  return {
    id: idMatch ? idMatch[1] : name,
    kind,
    name,
    type,
    argsstring,
    brief,
    detailed: detailedParsed.prose,
    returns: detailedParsed.returns,
    paramDocs: detailedParsed.paramDocs,
    params,
    enumvalues,
  };
}

function parseCompoundFile(filePath) {
  const xml = readFileSync(filePath, 'utf8');
  const defMatch = xml.match(/<compounddef\b[^>]*\bid="([^"]+)"[^>]*\bkind="([^"]+)"[^>]*>/);
  if (!defMatch) return null;

  const [, id, kind] = defMatch;
  const name = stripInlineXml(extractDirectTag(xml, 'compoundname'));
  if (!['class', 'struct', 'enum', 'namespace'].includes(kind)) return null;
  if (name.includes('detail')) return null;

  const locMatch = xml.match(/<location\b[^>]*\bfile="([^"]+)"/);
  const headerFile = locMatch ? locMatch[1].replace(/^.*?include[\\/]/, 'include/') : '';

  // Remove <sectiondef> blocks before reading compound-level brief/detailed descriptions
  // so member comments are never misattributed to the parent class/struct/namespace.
  const compoundOnlyXml = xml.replace(/<sectiondef\b[\s\S]*?<\/sectiondef>/gi, '');
  const brief = stripInlineXml(extractDirectTag(compoundOnlyXml, 'briefdescription'));
  const detailedParsed = parseDetailed(extractDirectTag(compoundOnlyXml, 'detaileddescription'));

  const members = extractAllTags(xml, 'memberdef')
    .map(parseMember)
    .filter(Boolean);

  if (kind === 'namespace' && members.length === 0) return null;

  return {
    id,
    kind,
    name,
    headerFile,
    brief,
    detailed: detailedParsed.prose,
    members,
  };
}

function main() {
  mkdirSync(outputDir, { recursive: true });
  const indexXml = join(xmlRoot, 'index.xml');
  if (!existsSync(indexXml)) {
    console.warn(`build-doxygen-api: XML not found at ${indexXml}; writing empty catalog`);
    writeFileSync(
      outputFile,
      `${JSON.stringify({ generatedAt: null, compounds: [] }, null, 2)}\n`,
      'utf8'
    );
    return;
  }

  const files = readdirSync(xmlRoot)
    .filter((f) => f.endsWith('.xml') && f !== 'index.xml')
    .sort();

  const compounds = files
    .map((f) => parseCompoundFile(join(xmlRoot, f)))
    .filter(Boolean)
    .sort((a, b) => a.name.localeCompare(b.name));

  writeFileSync(
    outputFile,
    `${JSON.stringify({ generatedAt: new Date().toISOString(), compounds }, null, 2)}\n`,
    'utf8'
  );
  console.log(`build-doxygen-api: parsed ${compounds.length} compounds from Doxygen XML`);
}

main();
