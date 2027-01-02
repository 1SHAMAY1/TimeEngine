import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const repoRoot = path.resolve(__dirname, '../../..')
const docsRoot = path.join(repoRoot, 'Docs')
const siteRoot = path.join(repoRoot, 'Tools', 'DocsSite')

const MEDIA_EXTS = new Set(['.png', '.jpg', '.jpeg', '.webp', '.gif', '.svg', '.mp4', '.webm', '.ico'])

const DEAD_SCRIPTS = [
  'GenerateProjectFiles.bat',
  'GenerateProjectFiles.sh',
  'BuildDebug.bat',
  'BuildDebug.sh',
  'Scripts/Linux/RunTests.sh',
  'Scripts/MCP_Tools.sh',
  'Scripts/parse_json.py'
]

const LEGACY_PATHS = [
  'Engine/Include/',
  'Engine/src/',
  'GameFrameWork/',
  'Utils/TEString.hpp',
  'Utils/MathUtils.hpp'
]

const LOCAL_MACHINE_PATHS = [
  'E:\\TimeEngine',
  'E:/TimeEngine',
  'file:///E:/',
  'file:///e:/',
  'C:\\Users\\',
  'C:/Users/'
]

const SLOP_PATTERNS = [
  /\bcommit\s+[0-9a-f]{7,40}\b/i,
  /^#{1,6}\s+.*\bPermutation Matrix\b/m,
  /^#{1,6}\s+.*\bPlain-English Overview\b/m
]

const errors = []

function report(file, message) {
  const rel = path.relative(repoRoot, file).replace(/\\/g, '/')
  errors.push(`${rel}: ${message}`)
}

function walk(dir, skipDirs = new Set()) {
  const out = []
  if (!fs.existsSync(dir)) return out
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name)
    if (entry.isDirectory()) {
      if (skipDirs.has(entry.name)) continue
      out.push(...walk(full, skipDirs))
    } else if (entry.isFile()) {
      out.push(full)
    }
  }
  return out
}

function isMediaUnderAllowedResources(absPath) {
  const rel = path.relative(repoRoot, absPath).replace(/\\/g, '/')
  if (rel.startsWith('Resources/')) return true
  if (/^Plugins\/(Shipping|Experimental)\/[^/]+\/Resources\//.test(rel)) return true
  return false
}

// 1. No stray in-tree or mirrored ARCHITECTURE.md files
for (const rootDir of ['Engine', 'Plugins', 'TimeEditor']) {
  const files = walk(path.join(repoRoot, rootDir), new Set(['.git', 'ThirdParty', 'Artifacts']))
  for (const f of files) {
    if (path.basename(f).toLowerCase() === 'architecture.md') {
      report(f, 'Stray in-tree ARCHITECTURE.md found (architecture docs must live exclusively under Docs/architecture/).')
    }
  }
}
if (fs.existsSync(path.join(docsRoot, 'Architecture'))) {
  const entries = walk(path.join(docsRoot, 'Architecture'))
  for (const f of entries) {
    if (path.basename(f).toLowerCase() === 'architecture.md') {
      report(f, 'Mirrored Docs/Architecture/ file found (must be consolidated into Docs/architecture/).')
    }
  }
}

// 2. Strict media residency: zero media binaries in Docs/ or Tools/DocsSite/ (excluding node_modules & .vitepress/dist)
for (const dir of [docsRoot, siteRoot]) {
  const files = walk(dir, new Set(['node_modules', 'dist', 'cache']))
  for (const f of files) {
    const ext = path.extname(f).toLowerCase()
    if (MEDIA_EXTS.has(ext)) {
      report(f, `Media binary found outside Resources/ or Plugins/**/Resources/: ${ext}`)
    }
  }
}

// Collect all markdown/doc files in scope
const docFiles = [
  ...walk(docsRoot).filter(f => f.endsWith('.md')),
  path.join(repoRoot, 'README.md'),
  path.join(repoRoot, '.github', 'CONTRIBUTING.md'),
  path.join(repoRoot, 'llms.txt'),
  path.join(repoRoot, 'llms.md'),
  path.join(repoRoot, 'AGENTS.md'),
  path.join(repoRoot, '.agentsrules'),
  path.join(repoRoot, '.agents', 'rules', 'priority.md'),
  path.join(repoRoot, 'Resources', 'TimeEngineResources.md'),
  path.join(repoRoot, 'Resources', 'Scripts', 'README.md'),
  path.join(repoRoot, 'Resources', 'StandardAssets', 'Mannequin2D', 'README.md')
].filter(f => fs.existsSync(f))

function stripFencedCodeBlocks(text) {
  return text.replace(/```[\s\S]*?```/g, '')
}

function resolveDocLink(fromFile, rawTarget) {
  const target = rawTarget.split('#')[0].split('?')[0].trim()
  if (!target) return { ok: true }
  if (/^(https?:|mailto:|tel:|data:|#)/i.test(target)) return { ok: true }

  const isInDocs = fromFile.startsWith(docsRoot + path.sep)

  // VitePress root-relative doc routes (e.g. /getting-started/installation, /reference/components/)
  if (target.startsWith('/')) {
    if (target === '/branding/TimeEngineIcon.png' || target === '/TimeEngine/branding/TimeEngineIcon.png') {
      return { ok: fs.existsSync(path.join(repoRoot, 'Resources', 'Branding', 'TimeEngineIcon.png')) }
    }
    if (target === '/llms.txt' || target === '/TimeEngine/llms.txt') {
      return { ok: fs.existsSync(path.join(repoRoot, 'llms.txt')) }
    }
    if (target.startsWith('/media/')) {
      return { ok: false, reason: `Copied /media/ URL forbidden; reference Resources/ or Plugins/**/Resources/ directly via relative path (${target}).` }
    }
    if (isInDocs) {
      const stripped = target.replace(/^\/+/, '').replace(/\/+$/, '')
      const candidates = stripped === ''
        ? [path.join(docsRoot, 'index.md')]
        : [
            path.join(docsRoot, stripped),
            path.join(docsRoot, `${stripped}.md`),
            path.join(docsRoot, stripped, 'index.md')
          ]
      return { ok: candidates.some(c => fs.existsSync(c)) }
    }
  }

  const resolved = path.resolve(path.dirname(fromFile), target)
  const candidates = [resolved, `${resolved}.md`, path.join(resolved, 'index.md')]
  const found = candidates.find(c => fs.existsSync(c))
  if (!found) {
    return { ok: false, reason: `Broken relative link: ${rawTarget}` }
  }

  const ext = path.extname(found).toLowerCase()
  if (isInDocs && MEDIA_EXTS.has(ext) && !isMediaUnderAllowedResources(found)) {
    return {
      ok: false,
      reason: `Media reference must resolve under Resources/ or Plugins/<Tier>/<Plugin>/Resources/: ${rawTarget}`
    }
  }
  return { ok: true }
}

const VALID_REPO_PREFIXES = [
  'Scripts/',
  'Engine/Source/',
  'Plugins/',
  'TimeEditor/Source/',
  'Tools/',
  'Resources/',
  '.github/'
]

for (const file of docFiles) {
  const raw = fs.readFileSync(file, 'utf8')
  const isInDocs = file.startsWith(docsRoot + path.sep)
  const isAgentRule = file.endsWith('AGENTS.md') || file.endsWith('.agentsrules') || file.includes(`${path.sep}.agents${path.sep}`)

  // 3. Dead script names
  for (const dead of DEAD_SCRIPTS) {
    if (raw.includes(dead)) {
      report(file, `Contains dead/non-existent script reference: "${dead}"`)
    }
  }

  // 4. Legacy pre-reorg paths
  for (const legacy of LEGACY_PATHS) {
    if (raw.includes(legacy)) {
      report(file, `Contains legacy pre-reorg path: "${legacy}"`)
    }
  }

  // 5. Hardcoded local machine paths (skip file:///e:/TimeEngine links only in .agents/AGENTS.md where editor links exist if any — actually ban everywhere!)
  const allowAgentsAbsolute = isAgentRule
  for (const loc of LOCAL_MACHINE_PATHS) {
    if (allowAgentsAbsolute && (loc === 'file:///e:/' || loc === 'file:///E:/')) continue
    if (raw.includes(loc)) {
      report(file, `Contains hardcoded local machine path: "${loc}"`)
    }
  }

  // 6. Slop / raw commit hashes inside Docs/
  if (isInDocs) {
    for (const pat of SLOP_PATTERNS) {
      const m = raw.match(pat)
      if (m) {
        report(file, `Contains banned boilerplate or raw commit hash in Docs/: "${m[0]}"`)
      }
    }
  }

  // 7. Banned TE:: / TimeEngine:: qualifiers inside C++ fenced code blocks
  const cppBlockRe = /```(?:cpp|c\+\+|hpp|h)\r?\n([\s\S]*?)```/gi
  let blockMatch
  while ((blockMatch = cppBlockRe.exec(raw)) !== null) {
    const lines = blockMatch[1].split(/\r?\n/)
    for (const line of lines) {
      if (/\/\/\s*(BAD|AVOID|FORBIDDEN|WRONG|NO)/i.test(line)) continue
      if (/\b(?:TE|TimeEngine)::[A-Za-z_]/.test(line)) {
        report(file, `Banned namespace qualifier in C++ code block: "${line.trim()}"`)
      }
    }
  }

  // 8. Markdown links & HTML src links (outside code blocks)
  const prose = stripFencedCodeBlocks(raw)
  const mdLinkRe = /!?\[[^\]]*\]\(([^)\s]+)(?:\s+"[^"]*")?\)/g
  let m
  while ((m = mdLinkRe.exec(prose)) !== null) {
    const check = resolveDocLink(file, m[1])
    if (!check.ok) {
      report(file, check.reason || `Broken Markdown link: ${m[1]}`)
    }
  }

  const htmlSrcRe = /<(?:img|video|source)\b[^>]*\bsrc=["']([^"']+)["']/gi
  while ((m = htmlSrcRe.exec(prose)) !== null) {
    const check = resolveDocLink(file, m[1])
    if (!check.ok) {
      report(file, check.reason || `Broken HTML media src: ${m[1]}`)
    }
  }

  // 9. Inline backticked repo paths existence check
  const inlineCodeRe = /`([^`\r\n]+)`/g
  while ((m = inlineCodeRe.exec(prose)) !== null) {
    const token = m[1].trim().replace(/\\/g, '/')
    if (token.includes(' ') || token.includes('<') || token.includes('>') || token.includes('*') || token.includes('{') || token.includes('...')) continue
    if (!VALID_REPO_PREFIXES.some(p => token.startsWith(p))) continue
    // Ignore obvious build outputs or dynamic sample paths
    if (token.startsWith('Artifacts/')) continue
    const cleanToken = token.replace(/\/+$/, '').split('#')[0]
    const full = path.join(repoRoot, cleanToken)
    if (!fs.existsSync(full)) {
      report(file, `Referenced repo path does not exist on disk: \`${token}\``)
    }
  }
}

// 10. llms.txt sync check
const llmsTxt = path.join(repoRoot, 'llms.txt')
if (fs.existsSync(llmsTxt)) {
  const txt = fs.readFileSync(llmsTxt, 'utf8')
  const requiredSections = ['getting-started', 'manual', 'reference', 'plugins', 'architecture']
  for (const sec of requiredSections) {
    if (!txt.includes(`Docs/${sec}/`) && !txt.includes(`/${sec}/`)) {
      report(llmsTxt, `Missing Docs section in llms.txt: "${sec}"`)
    }
  }
} else {
  report(llmsTxt, 'Root llms.txt is missing.')
}

// 11. Docs/site-manifest.json contract check
const manifestPath = path.join(docsRoot, 'site-manifest.json')
if (fs.existsSync(manifestPath)) {
  try {
    const manifest = JSON.parse(fs.readFileSync(manifestPath, 'utf8'))
    const iconFile = manifest.site?.brandingIcon
    if (!iconFile || !fs.existsSync(path.join(repoRoot, iconFile))) {
      report(manifestPath, `brandingIcon does not exist: "${iconFile}"`)
    }
    const llmsFile = manifest.site?.llmsTxt
    if (!llmsFile || !fs.existsSync(path.join(repoRoot, llmsFile))) {
      report(manifestPath, `llmsTxt does not exist: "${llmsFile}"`)
    }
    for (const mediaRoot of manifest.mediaRoots || []) {
      if (!fs.existsSync(path.join(repoRoot, mediaRoot))) {
        report(manifestPath, `mediaRoot does not exist: "${mediaRoot}"`)
      }
    }
    const checkRoute = (route, label) => {
      if (typeof route !== 'string' || !route.startsWith('/')) {
        report(manifestPath, `Invalid route for ${label}: "${route}"`)
        return
      }
      const stripped = route.replace(/^\/+/, '').replace(/\/+$/, '')
      const candidates = stripped === ''
        ? [path.join(docsRoot, 'index.md')]
        : [
            path.join(docsRoot, stripped),
            path.join(docsRoot, `${stripped}.md`),
            path.join(docsRoot, stripped, 'index.md')
          ]
      if (!candidates.some(c => fs.existsSync(c))) {
        report(manifestPath, `Route target missing in Docs/ for ${label}: "${route}"`)
      }
    }
    for (const navItem of manifest.nav || []) {
      checkRoute(navItem.link, `nav "${navItem.text}"`)
    }
    for (const [section, groups] of Object.entries(manifest.sidebar || {})) {
      for (const group of groups || []) {
        for (const item of group.items || []) {
          checkRoute(item.link, `sidebar[${section}] "${item.text}"`)
        }
      }
    }
  } catch (err) {
    report(manifestPath, `Invalid JSON: ${err?.message || err}`)
  }
} else {
  report(manifestPath, 'Docs/site-manifest.json is missing.')
}

console.log(`Checked ${docFiles.length} documentation files.`)
if (errors.length > 0) {
  console.error(`\nFAILED with ${errors.length} documentation verification error(s):\n`)
  for (const e of errors) console.error(`  - ${e}`)
  process.exit(1)
}
console.log('PASS: All documentation verification checks succeeded (0 errors).')
