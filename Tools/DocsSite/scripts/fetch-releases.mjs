import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const repoRoot = path.resolve(__dirname, '../../..')
const manifestPath = path.join(repoRoot, 'Docs', 'site-manifest.json')
const outDir = path.join(repoRoot, 'Tools', 'DocsSite', '.vitepress', 'generated')
const outFile = path.join(outDir, 'releases.json')

const ifMissing = process.argv.includes('--if-missing')

function readManifest() {
  if (!fs.existsSync(manifestPath)) {
    return {
      repo: {
        owner: 'TimeEngineOrg',
        name: 'TimeEngine',
        url: 'https://github.com/TimeEngineOrg/TimeEngine'
      }
    }
  }
  return JSON.parse(fs.readFileSync(manifestPath, 'utf8'))
}

function classifyPlatform(fileName) {
  const lower = fileName.toLowerCase()
  if (lower.includes('win') || lower.endsWith('.exe') || lower.endsWith('.msi')) {
    return lower.includes('arm64') ? 'Windows ARM64' : 'Windows x64'
  }
  if (lower.includes('mac') || lower.includes('darwin') || lower.includes('osx') || lower.endsWith('.dmg')) {
    if (lower.includes('arm64') || lower.includes('apple-silicon')) return 'macOS (Apple Silicon)'
    if (lower.includes('x64') || lower.includes('x86_64') || lower.includes('intel')) return 'macOS (Intel)'
    return 'macOS'
  }
  if (lower.includes('linux') || lower.endsWith('.appimage') || lower.endsWith('.deb') || lower.endsWith('.tar.gz')) {
    return lower.includes('arm64') ? 'Linux ARM64' : 'Linux x64'
  }
  return 'Source / Archive'
}

async function fetchTextWithTimeout(url, headers, timeoutMs = 8000) {
  const controller = new AbortController()
  const timer = setTimeout(() => controller.abort(), timeoutMs)
  try {
    const res = await fetch(url, { headers, signal: controller.signal })
    if (!res.ok) return null
    return await res.text()
  } catch {
    return null
  } finally {
    clearTimeout(timer)
  }
}

function writeJson(payload) {
  fs.mkdirSync(outDir, { recursive: true })
  fs.writeFileSync(outFile, JSON.stringify(payload, null, 2) + '\n', 'utf8')
}

async function main() {
  if (ifMissing && fs.existsSync(outFile)) {
    console.log('fetch-releases: using existing generated/releases.json')
    return
  }

  const manifest = readManifest()
  const owner = manifest.repo?.owner || 'TimeEngineOrg'
  const repo = manifest.repo?.name || 'TimeEngine'
  const repoUrl = manifest.repo?.url || `https://github.com/${owner}/${repo}`
  const apiUrl = `https://api.github.com/repos/${owner}/${repo}/releases?per_page=10`

  const headers = {
    Accept: 'application/vnd.github+json',
    'User-Agent': 'TimeEngine-DocsSite/1.0'
  }
  const token = process.env.GITHUB_TOKEN || process.env.GH_TOKEN
  if (token) {
    headers.Authorization = `Bearer ${token}`
  }

  const fallbackPayload = {
    generatedAt: new Date().toISOString(),
    repoUrl,
    source: 'fallback',
    releases: []
  }

  const controller = new AbortController()
  const timer = setTimeout(() => controller.abort(), 8000)
  let rawReleases = null
  try {
    const res = await fetch(apiUrl, { headers, signal: controller.signal })
    if (!res.ok) {
      console.warn(`fetch-releases: GitHub API returned HTTP ${res.status}; using empty fallback.`)
      writeJson(fallbackPayload)
      return
    }
    rawReleases = await res.json()
  } catch (err) {
    console.warn(`fetch-releases: unable to reach GitHub API (${err?.message || err}); using empty fallback.`)
    writeJson(fallbackPayload)
    return
  } finally {
    clearTimeout(timer)
  }

  if (!Array.isArray(rawReleases)) {
    writeJson(fallbackPayload)
    return
  }

  const releases = []
  for (const rel of rawReleases) {
    if (rel.draft) continue
    const rawAssets = Array.isArray(rel.assets) ? rel.assets : []
    const shaSidecars = new Map()
    for (const a of rawAssets) {
      if (typeof a.name === 'string' && a.name.toLowerCase().endsWith('.sha256')) {
        const baseName = a.name.slice(0, -'.sha256'.length)
        const text = await fetchTextWithTimeout(a.browser_download_url, { 'User-Agent': headers['User-Agent'] })
        if (text) {
          const match = text.trim().match(/([0-9a-fA-F]{64})/)
          if (match) shaSidecars.set(baseName, match[1].toLowerCase())
        }
      }
    }

    const assets = rawAssets
      .filter(a => typeof a.name === 'string' && !a.name.toLowerCase().endsWith('.sha256'))
      .map(a => {
        let sha256 = shaSidecars.get(a.name) || null
        if (!sha256 && typeof a.digest === 'string' && a.digest.startsWith('sha256:')) {
          sha256 = a.digest.slice('sha256:'.length).toLowerCase()
        }
        return {
          name: a.name,
          platform: classifyPlatform(a.name),
          sizeBytes: typeof a.size === 'number' ? a.size : 0,
          downloadUrl: a.browser_download_url,
          downloadCount: typeof a.download_count === 'number' ? a.download_count : 0,
          sha256
        }
      })

    releases.push({
      tagName: rel.tag_name,
      name: rel.name || rel.tag_name,
      publishedAt: rel.published_at || rel.created_at || '',
      prerelease: Boolean(rel.prerelease),
      htmlUrl: rel.html_url,
      body: typeof rel.body === 'string' ? rel.body : '',
      assets
    })
  }

  writeJson({
    generatedAt: new Date().toISOString(),
    repoUrl,
    source: 'github-api',
    releases
  })
  console.log(`fetch-releases: wrote ${releases.length} release(s) to generated/releases.json`)
}

main()
