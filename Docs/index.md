---
layout: home
title: TimeEngine
titleTemplate: ':title — Open-Source C++20 2D Game Engine & IGDE'
description: Open-source C++20 2D game engine and Integrated Game Development Environment (IGDE) for Windows, Linux, and macOS with pure ECS, OpenGL/Vulkan/DirectX 11/Metal/GLES RHI, Velox 2D physics, ForgeUI, TScript, and 32 built-in asset editors.

hero:
  name: TimeEngine
  text: C++20 Integrated Game Development Environment
  tagline: Unifying a deterministic 2D/3D engine runtime, 32 built-in asset editors, multi-backend RHI, TScript and C++ workflows, and profiling into one native workspace.
  image:
    src: /branding/TimeEngineIcon.png
    alt: TimeEngine
  actions:
    - theme: brand
      text: Get Started
      link: /getting-started/installation
    - theme: alt
      text: Downloads
      link: /downloads
    - theme: alt
      text: User Manual
      link: /manual/editor-workspace
    - theme: alt
      text: Engine Architecture
      link: /architecture/

features:
  - title: Unified IGDE Workspace
    details: Author scenes, edit sprites, animations, tilemaps, materials, UI canvases, audio buses, curves, and scripts inside TimeEditor or launch any editor standalone with AssetEditorHost.
    link: /manual/editor-workspace
    linkText: Explore the Workspace
  - title: Multi-Backend Graphics & UI
    details: Hardware-accelerated RHI supporting OpenGL 4.5+ DSA, DirectX 11, Vulkan 1.3, OpenGL ES 3.0, and Metal, paired with one-way TimeGUI & TimeHUD isolation over native ForgeUI.
    link: /architecture/runtime/rhi-and-renderer
    linkText: Read RHI Architecture
  - title: ECS, Velox Physics & Hybrid Scripting
    details: Data-oriented ECS with 39 core scene components, Velox XPBD 2D physics, embedded TScript, native C++20 game modules, and shadow-copy plugin hot-reload.
    link: /manual/scripting/tscript
    linkText: Learn Scripting
  - title: Automation, CLI & Plugins
    details: Headless testing, MP4 viewport recording, 19+ TimeEngineCLI commands, and dynamic .teplugin extensions.
    link: /manual/cli-and-automation
    linkText: View CLI & Automation
---

## Choose Your Track

| Track | Start Here | What It Covers |
| :--- | :--- | :--- |
| **Game Developers** | [Installation & Building](/getting-started/installation) · [User Manual](/manual/editor-workspace) · [Reference](/reference/components/) | Building TimeEditor, creating projects from templates, scenes, `.teasset` workflows, components, all 32 asset editors, TScript/C++ scripting, and plugins. |
| **Engine Contributors** | [System Overview](/architecture/) · [Build System & TEHT](/architecture/build-and-tooling) · [Coding Standards](/architecture/coding-standards) | Layer architecture across 12 Runtime and 5 Framework subsystems, standalone engine types, vendor isolation rules, RHI backends, and extending the engine. |

::: info Development Status
TimeEngine's core 2D runtime, ECS, Velox XPBD physics, batched `Renderer2D`, audio, UI, TScript/C++ hybrid pipeline, 32 built-in asset editors, `TimeEngineCLI`, and 3 Shipping plugins are active and testable today. Full deterministic time manipulation (runtime snapshot rewind and state branching) and 3D rendering remain active architectural goals under development.
:::
