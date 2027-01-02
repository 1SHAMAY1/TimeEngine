import type { Theme } from 'vitepress'
import DefaultTheme from 'vitepress/theme'
import DownloadPortal from './components/DownloadPortal.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('DownloadPortal', DownloadPortal)
  }
} satisfies Theme
