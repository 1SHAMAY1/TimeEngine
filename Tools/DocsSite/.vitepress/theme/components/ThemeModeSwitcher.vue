<script lang="ts" setup>
import { useData } from 'vitepress'
import { onMounted, ref } from 'vue'

type ThemeMode = 'auto' | 'light' | 'dark'

const THEME_MODE_KEY = 'te-theme-mode'

const OPTIONS: Array<{ value: ThemeMode; label: string; title: string }> = [
  { value: 'auto', label: 'System', title: 'Use system default theme' },
  { value: 'light', label: 'Light', title: 'Switch to light theme' },
  { value: 'dark', label: 'Dark', title: 'Switch to dark theme' }
]

// Shared across all mounted switcher instances (desktop navbar, tablet flyout, mobile drawer).
const currentMode = ref<ThemeMode>('auto')
let listenersBound = false
let hydrated = false

const { isDark } = useData()

function readStoredMode(): ThemeMode {
  if (typeof window === 'undefined') return 'auto'
  const raw = window.localStorage.getItem(THEME_MODE_KEY)
  if (raw === 'light' || raw === 'dark' || raw === 'auto') return raw
  return 'auto'
}

function getSystemPrefersDark(): boolean {
  if (typeof window === 'undefined' || !window.matchMedia) return false
  return window.matchMedia('(prefers-color-scheme: dark)').matches
}

function applyMode(mode: ThemeMode, persist: boolean) {
  currentMode.value = mode
  if (persist && typeof window !== 'undefined') {
    window.localStorage.setItem(THEME_MODE_KEY, mode)
  }
  const shouldDark = mode === 'auto' ? getSystemPrefersDark() : mode === 'dark'
  if (typeof document !== 'undefined') {
    document.documentElement.classList.toggle('dark', shouldDark)
    document.documentElement.style.colorScheme = shouldDark ? 'dark' : 'light'
  }
  isDark.value = shouldDark
}

function setMode(mode: ThemeMode) {
  applyMode(mode, true)
}

onMounted(() => {
  if (!hydrated) {
    hydrated = true
    applyMode(readStoredMode(), false)
  } else {
    currentMode.value = readStoredMode()
  }

  if (!listenersBound && typeof window !== 'undefined') {
    listenersBound = true

    window.addEventListener('storage', (ev: StorageEvent) => {
      if (ev.key === THEME_MODE_KEY) {
        applyMode(readStoredMode(), false)
      }
    })

    if (window.matchMedia) {
      const mql = window.matchMedia('(prefers-color-scheme: dark)')
      const onSystemChange = () => {
        if (readStoredMode() === 'auto') {
          applyMode('auto', false)
        }
      }
      if (typeof mql.addEventListener === 'function') {
        mql.addEventListener('change', onSystemChange)
      } else if (typeof mql.addListener === 'function') {
        mql.addListener(onSystemChange)
      }
    }
  }
})
</script>

<template>
  <div class="te-theme-switcher" role="radiogroup" aria-label="Theme mode">
    <button
      v-for="opt in OPTIONS"
      :key="opt.value"
      type="button"
      role="radio"
      class="te-theme-btn"
      :class="{ active: currentMode === opt.value }"
      :aria-checked="currentMode === opt.value"
      :aria-label="opt.title"
      :title="opt.title"
      @click="setMode(opt.value)"
    >
      <!-- System / monitor icon -->
      <svg
        v-if="opt.value === 'auto'"
        viewBox="0 0 24 24"
        width="14"
        height="14"
        fill="none"
        stroke="currentColor"
        stroke-width="2"
        stroke-linecap="round"
        stroke-linejoin="round"
        aria-hidden="true"
      >
        <rect x="2" y="3" width="20" height="14" rx="2" ry="2" />
        <line x1="8" y1="21" x2="16" y2="21" />
        <line x1="12" y1="17" x2="12" y2="21" />
      </svg>
      <!-- Light / sun icon -->
      <svg
        v-else-if="opt.value === 'light'"
        viewBox="0 0 24 24"
        width="14"
        height="14"
        fill="none"
        stroke="currentColor"
        stroke-width="2"
        stroke-linecap="round"
        stroke-linejoin="round"
        aria-hidden="true"
      >
        <circle cx="12" cy="12" r="4" />
        <line x1="12" y1="2" x2="12" y2="4" />
        <line x1="12" y1="20" x2="12" y2="22" />
        <line x1="4.93" y1="4.93" x2="6.34" y2="6.34" />
        <line x1="17.66" y1="17.66" x2="19.07" y2="19.07" />
        <line x1="2" y1="12" x2="4" y2="12" />
        <line x1="20" y1="12" x2="22" y2="12" />
        <line x1="4.93" y1="19.07" x2="6.34" y2="17.66" />
        <line x1="17.66" y1="6.34" x2="19.07" y2="4.93" />
      </svg>
      <!-- Dark / moon icon -->
      <svg
        v-else
        viewBox="0 0 24 24"
        width="14"
        height="14"
        fill="none"
        stroke="currentColor"
        stroke-width="2"
        stroke-linecap="round"
        stroke-linejoin="round"
        aria-hidden="true"
      >
        <path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z" />
      </svg>
    </button>
  </div>
</template>

<style scoped>
.te-theme-switcher {
  display: inline-flex;
  align-items: center;
  gap: 2px;
  padding: 2px;
  border-radius: 999px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
}

.te-theme-btn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 24px;
  height: 24px;
  border: 0;
  border-radius: 999px;
  padding: 0;
  background: transparent;
  color: var(--vp-c-text-2);
  cursor: pointer;
  transition: background-color 0.2s, color 0.2s;
}

.te-theme-btn:hover {
  color: var(--vp-c-text-1);
}

.te-theme-btn:focus-visible {
  outline: 2px solid var(--vp-c-brand-1);
  outline-offset: 1px;
}

.te-theme-btn.active {
  background: var(--vp-c-bg);
  color: var(--vp-c-brand-1);
  box-shadow: 0 1px 2px rgba(0, 0, 0, 0.12);
}
</style>
