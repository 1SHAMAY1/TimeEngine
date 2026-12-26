import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { withMermaid } from 'vitepress-plugin-mermaid'

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const siteRoot = path.resolve(__dirname, '..')
const repoRoot = path.resolve(__dirname, '../../..')
const brandIconPath = path.join(repoRoot, 'Resources', 'Branding', 'TimeEngineIcon.png')
const llmsTxtPath = path.join(repoRoot, 'llms.txt')

function repoStaticBridge() {
  return {
    name: 'timeengine-repo-static-bridge',
    configureServer(server: { middlewares: { use: Function } }) {
      server.middlewares.use((req: any, res: any, next: any) => {
        const cleanUrl = (req.url || '').split('?')[0]
        if (
          cleanUrl === '/TimeEngine/branding/TimeEngineIcon.png' ||
          cleanUrl === '/branding/TimeEngineIcon.png'
        ) {
          if (fs.existsSync(brandIconPath)) {
            res.setHeader('Content-Type', 'image/png')
            res.end(fs.readFileSync(brandIconPath))
            return
          }
        }
        if (cleanUrl === '/TimeEngine/llms.txt' || cleanUrl === '/llms.txt') {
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
  title: 'TimeEngine',
  description:
    'C++20 Integrated Game Development Environment (IGDE) — User Manual, Reference, and Engine Architecture',
  base: '/TimeEngine/',
  srcDir: '../../Docs',
  outDir: path.join(__dirname, 'dist'),
  cacheDir: path.join(__dirname, 'cache'),
  cleanUrls: true,
  lastUpdated: true,
  ignoreDeadLinks: false,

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
    ['link', { rel: 'icon', type: 'image/png', href: '/TimeEngine/branding/TimeEngineIcon.png' }]
  ],

  vite: {
    resolve: {
      alias: {
        'vue/server-renderer': path.join(siteRoot, 'node_modules/vue/server-renderer/index.mjs'),
        vue: path.join(siteRoot, 'node_modules/vue/dist/vue.runtime.esm-bundler.js')
      }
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
    if (fs.existsSync(llmsTxtPath)) {
      fs.copyFileSync(llmsTxtPath, path.join(siteConfig.outDir, 'llms.txt'))
    }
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
      pattern: 'https://github.com/1SHAMAY1/TimeEngine/edit/main/Docs/:path',
      text: 'Edit this page on GitHub'
    },
    socialLinks: [
      { icon: 'github', link: 'https://github.com/1SHAMAY1/TimeEngine' }
    ],

    nav: [
      { text: 'Getting Started', link: '/getting-started/installation', activeMatch: '^/getting-started/' },
      { text: 'Manual', link: '/manual/editor-workspace', activeMatch: '^/manual/' },
      { text: 'Reference', link: '/reference/components/', activeMatch: '^/reference/' },
      { text: 'Plugins', link: '/plugins/', activeMatch: '^/plugins/' },
      { text: 'Architecture', link: '/architecture/', activeMatch: '^/architecture/' }
    ],

    sidebar: {
      '/getting-started/': [
        {
          text: 'Getting Started',
          items: [
            { text: 'Installation & Building', link: '/getting-started/installation' },
            { text: 'Your First Project', link: '/getting-started/first-project' },
            { text: 'Editor & Demo Showcase', link: '/getting-started/showcase' }
          ]
        }
      ],

      '/manual/': [
        {
          text: 'Workspace & Core Workflows',
          collapsed: false,
          items: [
            { text: 'Editor Workspace', link: '/manual/editor-workspace' },
            { text: 'Scenes & ECS', link: '/manual/scenes-and-ecs' },
            { text: 'Assets & .teasset Pipeline', link: '/manual/assets-and-teasset' }
          ]
        },
        {
          text: 'Engine Systems',
          collapsed: false,
          items: [
            { text: 'Rendering & 2D Lighting', link: '/manual/rendering-and-lighting' },
            { text: 'Physics & Collision', link: '/manual/physics-and-collision' },
            { text: 'Audio & Mixing', link: '/manual/audio' },
            { text: 'UI & HUD', link: '/manual/ui-and-hud' },
            { text: 'Input System', link: '/manual/input-system' }
          ]
        },
        {
          text: 'Scripting & Automation',
          collapsed: false,
          items: [
            { text: 'TScript Language Guide', link: '/manual/scripting/tscript' },
            { text: 'C++ & Hybrid Workflow', link: '/manual/scripting/cpp-and-hybrid' },
            { text: 'CLI, Headless & Testing', link: '/manual/cli-and-automation' }
          ]
        }
      ],

      '/reference/': [
        {
          text: 'Components',
          collapsed: false,
          items: [
            { text: 'Component Index', link: '/reference/components/' },
            { text: 'Rendering & Animation', link: '/reference/components/rendering-and-animation' },
            { text: 'Physics & Movement', link: '/reference/components/physics-and-movement' },
            { text: 'Gameplay, Audio, UI & Scene', link: '/reference/components/gameplay-audio-ui-scene' }
          ]
        },
        {
          text: 'Asset Editors',
          collapsed: false,
          items: [
            { text: 'Asset Editor Index', link: '/reference/asset-editors/' },
            { text: 'Visual 2D Editors', link: '/reference/asset-editors/visual-2d' },
            { text: 'Audio Editors', link: '/reference/asset-editors/audio' },
            { text: 'Data & Scripting Editors', link: '/reference/asset-editors/data-and-scripting' },
            { text: 'Gameplay & AI Editors', link: '/reference/asset-editors/gameplay-and-ai' }
          ]
        },
        {
          text: 'CLI & Build Reference',
          collapsed: false,
          items: [
            { text: 'CLI Commands & Launch Flags', link: '/reference/cli-and-flags' },
            { text: 'Build Options & Rule Checker', link: '/reference/build-options' }
          ]
        }
      ],

      '/plugins/': [
        {
          text: 'Plugin System',
          items: [
            { text: 'Overview & Lifecycle', link: '/plugins/' }
          ]
        },
        {
          text: 'Shipping Plugins',
          collapsed: false,
          items: [
            { text: 'SpriteEditorPlugin', link: '/plugins/shipping/sprite-editor' },
            { text: 'DialogueRunnerPlugin', link: '/plugins/shipping/dialogue-runner' },
            { text: 'Lighting2DPlugin', link: '/plugins/shipping/lighting-2d' },
            { text: 'MCPPlugin', link: '/plugins/shipping/mcp' }
          ]
        },
        {
          text: 'Experimental Plugins',
          collapsed: false,
          items: [
            { text: 'Active Experimental Overview', link: '/plugins/experimental/' },
            { text: 'Visual & Animation', link: '/plugins/experimental/visual-and-animation' },
            { text: 'World, Gameplay & Audio', link: '/plugins/experimental/world-and-audio' }
          ]
        }
      ],

      '/architecture/': [
        {
          text: 'Foundations',
          collapsed: false,
          items: [
            { text: 'System Overview', link: '/architecture/' },
            { text: 'Build System, TEHT & Tooling', link: '/architecture/build-and-tooling' },
            { text: 'Coding Standards & Rules', link: '/architecture/coding-standards' }
          ]
        },
        {
          text: 'Runtime Subsystems',
          collapsed: false,
          items: [
            { text: 'Core', link: '/architecture/runtime/core' },
            { text: 'RHI & Renderer2D', link: '/architecture/runtime/rhi-and-renderer' },
            { text: 'Scene (ECS) & Physics', link: '/architecture/runtime/scene-and-physics' },
            { text: 'Scripting & Network', link: '/architecture/runtime/scripting-and-network' },
            { text: 'UI, Window, Video & Testing', link: '/architecture/runtime/ui-window-video-testing' }
          ]
        },
        {
          text: 'Framework, Editor & Extensions',
          collapsed: false,
          items: [
            { text: 'Framework & TimeEditor', link: '/architecture/framework-and-editor' },
            { text: 'Extending TimeEngine', link: '/architecture/extending' }
          ]
        }
      ]
    }
  }
})
