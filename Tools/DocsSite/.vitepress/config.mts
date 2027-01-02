import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { withMermaid } from 'vitepress-plugin-mermaid'

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const siteRoot = path.resolve(__dirname, '..')
const repoRoot = path.resolve(__dirname, '../../..')
const manifestPath = path.join(repoRoot, 'Docs', 'site-manifest.json')
const manifest = JSON.parse(fs.readFileSync(manifestPath, 'utf8'))

const brandIconPath = path.join(repoRoot, manifest.site.brandingIcon)
const ogImagePath = path.join(repoRoot, manifest.site.ogImage)
const llmsTxtPath = path.join(repoRoot, manifest.site.llmsTxt)
const siteUrl = manifest.site.url.endsWith('/') ? manifest.site.url : `${manifest.site.url}/`
const ogImageUrl = `${siteUrl}branding/og-preview.png`
const generatedReleasesPath = path.join(__dirname, 'generated', 'releases.json')

// Ensure generated/releases.json exists even if VitePress is invoked directly without fetch-releases.mjs
if (!fs.existsSync(generatedReleasesPath)) {
  fs.mkdirSync(path.dirname(generatedReleasesPath), { recursive: true })
  fs.writeFileSync(
    generatedReleasesPath,
    JSON.stringify(
      {
        generatedAt: new Date().toISOString(),
        repoUrl: manifest.repo.url,
        source: 'fallback',
        releases: []
      },
      null,
      2
    ) + '\n',
    'utf8'
  )
}

function repoStaticBridge() {
  return {
    name: 'timeengine-repo-static-bridge',
    configureServer(server: { middlewares: { use: Function } }) {
      server.middlewares.use((req: any, res: any, next: any) => {
        const cleanUrl = (req.url || '').split('?')[0]
        if (
          cleanUrl === `${manifest.site.base}branding/TimeEngineIcon.png` ||
          cleanUrl === '/branding/TimeEngineIcon.png'
        ) {
          if (fs.existsSync(brandIconPath)) {
            res.setHeader('Content-Type', 'image/png')
            res.end(fs.readFileSync(brandIconPath))
            return
          }
        }
        if (
          cleanUrl === `${manifest.site.base}llms.txt` ||
          cleanUrl === '/llms.txt'
        ) {
          if (fs.existsSync(llmsTxtPath)) {
            res.setHeader('Content-Type', 'text/plain; charset=utf-8')
            res.end(fs.readFileSync(llmsTxtPath))
            return
          }
        }
        next()
      })
    }
  }
}

export default withMermaid({
  lang: 'en-US',
  title: manifest.site.title,
  description: manifest.site.description,
  base: manifest.site.base,
  srcDir: '../../Docs',
  outDir: path.join(__dirname, 'dist'),
  cacheDir: path.join(__dirname, 'cache'),
  cleanUrls: true,
  lastUpdated: true,
  appearance: true,
  ignoreDeadLinks: false,
  sitemap: {
    hostname: siteUrl
  },

  markdown: {
    languageAlias: {
      tscript: 'cpp'
    }
  },

  mermaid: {
    flowchart: {
      htmlLabels: true,
      padding: 16,
      wrappingWidth: 260
    }
  },

  head: [
    ['link', { rel: 'icon', type: 'image/png', href: `${manifest.site.base}branding/TimeEngineIcon.png` }],
    ['meta', { name: 'google-site-verification', content: 'sbfvggm7xB5TslPbipPCdfZNQTBoqlUJO2c0_lvthAI' }],
    ['meta', { name: 'theme-color', content: '#0969da' }],
    ['meta', { name: 'author', content: 'Shankharaj Datta' }],
    ['meta', { name: 'keywords', content: 'TimeEngine, C++20 game engine, 2D game engine, IGDE, ECS, entity component system, Vulkan, OpenGL, DirectX 11, Metal, OpenGL ES, Velox physics, ForgeUI, TScript, sprite editor, open source game engine' }],
    ['meta', { property: 'og:site_name', content: manifest.site.title }],
    ['meta', { property: 'og:type', content: 'website' }],
    ['meta', { property: 'og:locale', content: 'en_US' }],
    ['meta', { name: 'twitter:card', content: 'summary_large_image' }],
    [
      'script',
      { id: 'te-init-theme-mode' },
      `;(() => {
        try {
          const mode = localStorage.getItem('te-theme-mode') || 'auto';
          const prefersDark = window.matchMedia('(prefers-color-scheme: dark)').matches;
          const isDark = mode === 'auto' ? prefersDark : mode === 'dark';
          document.documentElement.classList.toggle('dark', isDark);
          document.documentElement.style.colorScheme = isDark ? 'dark' : 'light';
        } catch {}
      })();`
    ]
  ],

  transformHead({ pageData }) {
    const rawPath = pageData.relativePath
      .replace(/\.md$/, '')
      .replace(/(^|\/)index$/, '')
    const canonicalUrl = rawPath ? `${siteUrl}${rawPath}` : siteUrl
    const pageTitle = pageData.title && pageData.title !== manifest.site.title
      ? `${pageData.title} | ${manifest.site.title}`
      : `${manifest.site.title} — Open-Source C++20 2D Game Engine & IGDE`
    const pageDescription = pageData.description || manifest.site.description

    const tags: Array<[string, Record<string, string>] | [string, Record<string, string>, string]> = [
      ['link', { rel: 'canonical', href: canonicalUrl }],
      ['meta', { property: 'og:title', content: pageTitle }],
      ['meta', { property: 'og:description', content: pageDescription }],
      ['meta', { property: 'og:url', content: canonicalUrl }],
      ['meta', { property: 'og:image', content: ogImageUrl }],
      ['meta', { property: 'og:image:alt', content: 'TimeEngine editor viewport and 2D scene workspace' }],
      ['meta', { name: 'twitter:title', content: pageTitle }],
      ['meta', { name: 'twitter:description', content: pageDescription }],
      ['meta', { name: 'twitter:image', content: ogImageUrl }]
    ]

    if (pageData.relativePath === 'index.md') {
      tags.push([
        'script',
        { type: 'application/ld+json' },
        JSON.stringify({
          '@context': 'https://schema.org',
          '@type': 'SoftwareSourceCode',
          name: manifest.site.title,
          description: manifest.site.description,
          url: siteUrl,
          codeRepository: manifest.repo.url,
          programmingLanguage: ['C++20', 'TScript'],
          operatingSystem: ['Windows', 'Linux', 'macOS'],
          license: 'https://opensource.org/licenses/MIT',
          applicationCategory: 'DeveloperApplication',
          image: ogImageUrl
        })
      ])
    }

    return tags
  },

  vite: {
    resolve: {
      alias: [
        {
          find: /^.*[\\/]VPSwitchAppearance\.vue$/,
          replacement: path.join(__dirname, 'theme/components/ThemeModeSwitcher.vue')
        },
        {
          find: 'vue/server-renderer',
          replacement: path.join(siteRoot, 'node_modules/vue/server-renderer/index.mjs')
        },
        {
          find: 'vue',
          replacement: path.join(siteRoot, 'node_modules/vue/dist/vue.runtime.esm-bundler.js')
        }
      ]
    },
    server: {
      fs: {
        allow: [repoRoot]
      }
    },
    plugins: [repoStaticBridge()]
  },

  buildEnd(siteConfig) {
    const outBrandingDir = path.join(siteConfig.outDir, 'branding')
    if (fs.existsSync(brandIconPath)) {
      fs.mkdirSync(outBrandingDir, { recursive: true })
      fs.copyFileSync(brandIconPath, path.join(outBrandingDir, 'TimeEngineIcon.png'))
    }
    if (fs.existsSync(ogImagePath)) {
      fs.mkdirSync(outBrandingDir, { recursive: true })
      fs.copyFileSync(ogImagePath, path.join(outBrandingDir, 'og-preview.png'))
    }
    if (fs.existsSync(llmsTxtPath)) {
      fs.copyFileSync(llmsTxtPath, path.join(siteConfig.outDir, 'llms.txt'))
    }
    fs.writeFileSync(
      path.join(siteConfig.outDir, 'robots.txt'),
      `User-agent: *\nAllow: /\n\nSitemap: ${siteUrl}sitemap.xml\n`,
      'utf8'
    )
  },

  themeConfig: {
    logo: '/branding/TimeEngineIcon.png',
    search: {
      provider: 'local'
    },
    outline: {
      level: [2, 3]
    },
    editLink: {
      pattern: `${manifest.repo.url}/edit/${manifest.repo.branch}/Docs/:path`,
      text: 'Edit this page on GitHub'
    },
    socialLinks: [
      { icon: 'github', link: manifest.repo.url }
    ],

    nav: manifest.nav,
    sidebar: manifest.sidebar
  }
})
