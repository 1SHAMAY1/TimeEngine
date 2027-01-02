<script lang="ts" setup>
import { withBase } from 'vitepress'
import { computed, ref } from 'vue'
import releasesData from '../../generated/releases.json'

interface ReleaseAsset {
  name: string
  platform: string
  sizeBytes: number
  downloadUrl: string
  downloadCount: number
  sha256: string | null
}

interface ReleaseEntry {
  tagName: string
  name: string
  publishedAt: string
  prerelease: boolean
  htmlUrl: string
  body: string
  assets: ReleaseAsset[]
}

const repoUrl = computed(() => releasesData.repoUrl || 'https://github.com/TimeEngineOrg/TimeEngine')
const releases = computed<ReleaseEntry[]>(() =>
  Array.isArray(releasesData.releases) ? (releasesData.releases as ReleaseEntry[]) : []
)
const latest = computed(() => releases.value[0] || null)
const previousReleases = computed(() => releases.value.slice(1))

const copiedKey = ref<string | null>(null)

function formatSize(bytes: number): string {
  if (!bytes || bytes <= 0) return 'Unknown size'
  const units = ['B', 'KB', 'MB', 'GB']
  let size = bytes
  let idx = 0
  while (size >= 1024 && idx < units.length - 1) {
    size /= 1024
    idx++
  }
  return `${size.toFixed(size >= 100 || idx === 0 ? 0 : 1)} ${units[idx]}`
}

function formatDate(iso: string): string {
  if (!iso) return ''
  const d = new Date(iso)
  if (Number.isNaN(d.getTime())) return iso
  return d.toLocaleDateString('en-US', {
    year: 'numeric',
    month: 'short',
    day: 'numeric'
  })
}

async function copyChecksum(key: string, sha256: string) {
  try {
    await navigator.clipboard.writeText(sha256)
    copiedKey.value = key
    setTimeout(() => {
      if (copiedKey.value === key) copiedKey.value = null
    }, 1800)
  } catch {
    copiedKey.value = null
  }
}
</script>

<template>
  <div class="te-dl-root">
    <div v-if="latest" class="te-dl-card">
      <div class="te-dl-header">
        <div class="te-dl-title-row">
          <h3 class="te-dl-version">{{ latest.name || latest.tagName }}</h3>
          <span class="te-dl-badge" :class="{ prerelease: latest.prerelease }">
            {{ latest.prerelease ? 'Pre-release' : 'Latest' }}
          </span>
        </div>
        <span v-if="latest.publishedAt" class="te-dl-date">
          Released {{ formatDate(latest.publishedAt) }}
        </span>
      </div>

      <div v-if="latest.assets.length > 0" class="te-dl-assets">
        <div v-for="asset in latest.assets" :key="asset.name" class="te-dl-asset">
          <div class="te-dl-asset-head">
            <span class="te-dl-platform">{{ asset.platform }}</span>
            <span class="te-dl-size">{{ formatSize(asset.sizeBytes) }}</span>
          </div>
          <div class="te-dl-filename">{{ asset.name }}</div>
          <div class="te-dl-actions">
            <a class="te-dl-btn" :href="asset.downloadUrl" target="_blank" rel="noopener noreferrer">
              Download
            </a>
            <button
              v-if="asset.sha256"
              type="button"
              class="te-dl-btn secondary"
              @click="copyChecksum(`${latest.tagName}:${asset.name}`, asset.sha256)"
            >
              {{ copiedKey === `${latest.tagName}:${asset.name}` ? 'SHA-256 Copied' : 'Copy SHA-256' }}
            </button>
          </div>
          <p v-if="asset.sha256" class="te-dl-checksum">
            sha256: {{ asset.sha256 }}
          </p>
        </div>
      </div>
      <p v-else class="te-dl-meta">
        This release does not attach binary archives yet.
        <a :href="latest.htmlUrl" target="_blank" rel="noopener noreferrer">View on GitHub</a>
      </p>

      <div class="te-dl-empty-actions">
        <a class="te-dl-btn secondary" :href="latest.htmlUrl" target="_blank" rel="noopener noreferrer">
          Release on GitHub
        </a>
        <a class="te-dl-btn secondary" :href="withBase('/getting-started/installation')">
          Build from Source
        </a>
      </div>

      <details v-if="latest.body" class="te-dl-notes">
        <summary>Release Notes</summary>
        <pre>{{ latest.body }}</pre>
      </details>
    </div>

    <div v-else class="te-dl-card">
      <div class="te-dl-header">
        <div class="te-dl-title-row">
          <h3 class="te-dl-version">No Pre-Built Releases Published Yet</h3>
          <span class="te-dl-badge prerelease">Build from Source</span>
        </div>
      </div>
      <p class="te-dl-meta">
        Pre-built binaries appear here automatically whenever a tagged release (<code>v*</code>) is
        published on GitHub Releases. Right now, build <code>TimeEditor</code> directly from source
        for Windows, Linux, or macOS.
      </p>
      <div class="te-dl-empty-actions">
        <a class="te-dl-btn" :href="withBase('/getting-started/installation')">
          Build from Source
        </a>
        <a
          class="te-dl-btn secondary"
          :href="`${repoUrl}/releases`"
          target="_blank"
          rel="noopener noreferrer"
        >
          GitHub Releases
        </a>
        <a class="te-dl-btn secondary" :href="withBase('/getting-started/showcase')">
          View Showcase
        </a>
      </div>
    </div>

    <div v-if="previousReleases.length > 0" class="te-dl-previous">
      <h3>Previous Releases</h3>
      <div v-for="rel in previousReleases" :key="rel.tagName" class="te-dl-card">
        <div class="te-dl-header">
          <div class="te-dl-title-row">
            <strong class="te-dl-version">{{ rel.name || rel.tagName }}</strong>
            <span v-if="rel.prerelease" class="te-dl-badge prerelease">Pre-release</span>
          </div>
          <span v-if="rel.publishedAt" class="te-dl-date">{{ formatDate(rel.publishedAt) }}</span>
        </div>
        <div v-if="rel.assets.length > 0" class="te-dl-assets">
          <div v-for="asset in rel.assets" :key="asset.name" class="te-dl-asset">
            <div class="te-dl-asset-head">
              <span class="te-dl-platform">{{ asset.platform }}</span>
              <span class="te-dl-size">{{ formatSize(asset.sizeBytes) }}</span>
            </div>
            <div class="te-dl-filename">{{ asset.name }}</div>
            <div class="te-dl-actions">
              <a class="te-dl-btn secondary" :href="asset.downloadUrl" target="_blank" rel="noopener noreferrer">
                Download
              </a>
              <button
                v-if="asset.sha256"
                type="button"
                class="te-dl-btn secondary"
                @click="copyChecksum(`${rel.tagName}:${asset.name}`, asset.sha256)"
              >
                {{ copiedKey === `${rel.tagName}:${asset.name}` ? 'SHA-256 Copied' : 'Copy SHA-256' }}
              </button>
            </div>
          </div>
        </div>
        <a class="te-dl-meta" :href="rel.htmlUrl" target="_blank" rel="noopener noreferrer">
          View {{ rel.tagName }} on GitHub
        </a>
      </div>
    </div>
  </div>
</template>
