# TimeEngine | Resources

This directory contains the static assets, starter libraries, showcase scenes, and identity files for TimeEngine.

## Directory Structure

### 1. Audio (`/Audio`)
Ready-to-use **44.1 kHz, 16-bit PCM WAV** starter audio library:
- `SampleTone.wav` — default reference clip used by `AudioAssetEditor`
- **BGM (`/Audio/BGM`)** — 8 themed music tracks & variations (Overworld Day/Night, Arcade Action/Hurry, Dungeon Mystery, Boss Battle, Cozy Town, Victory Fanfare)
- **Ambience (`/Audio/Ambience`)** — 3 seamless world/spatial loops (Wind, Campfire, Waterfall)
- **SFX (`/Audio/SFX`)** — 12 core 2D gameplay sound effects
- **UI (`/Audio/UI`)** — 5 tactile UI interaction sounds
- **Footsteps (`/Audio/Footsteps`)** — Grass & Stone footsteps

### 2. Starter Media Assets (`/Assets`)
Raw starter PNG textures used by the editor and sample projects:
- **Sprites (`/Assets/Sprites`)** — `Starter_Collectibles.png`
- **Tilesets (`/Assets/Tilesets`)** — `Starter_Terrain_Tiles.png`
- **UI Skins (`/Assets/UI/Skins`)** — 9-slice button, panel, checkbox, toggle, slider, tab, and input box textures

All serialized `.teasset` showcase scenes and assets live inside [`../Samples/SampleShowcase/TScript/Assets/`](../Samples/SampleShowcase/TScript/Assets/).

### 3. Standard Assets (`/StandardAssets`)
Neutral articulated pixel-art `Mannequin2D` character sheets (`32×32` cells) for prototyping.

### 4. Script Guide (`/Scripts`)
Documentation for TimeEngine's pure-ECS TScript API in [`Resources/Scripts/README.md`](Scripts/README.md). Runnable serialized TScript `.teasset` files live in `Samples/SampleShowcase/TScript/Assets/Scripting/` and `Samples/SampleShowcase/TScript/Assets/PCG/`.

### 5. Media (`/Media`)
Captured showcase media referenced by `README.md` and [`Docs/getting-started/showcase.md`](../Docs/getting-started/showcase.md):
- **Screenshots (`/Media/Screenshots`)** — editor captures (`Editor_SplashScreen.png`, `Editor_ProjectLauncher.png`, `Editor_Viewport_Scene.png`, `screen/ProjectHub_CreateNewProject.png`) and showcase captures (`Showcase_2D_Physics.png`, `Showcase_Lighting_PostProcess.png`, `Showcase_Material.png`, `Showcase_ParticleFX.png`, `Showcase_PCG.png`, `Showcase_UI_HUD.png`)
- **EditorScreenshots (`/Media/EditorScreenshots`)** — 71 flattened asset-editor captures at the root plus the full `EditorUI/` suite (`editor/`, `panel/`, `mode/`, `modal/`, `popup/`, `settings/`)
- **Recordings (`/Media/Recordings`)** — H.264 MP4 gameplay recordings (`Showcase_2D_Physics.mp4`, `Showcase_ParticleFX.mp4`)

| Physics | ParticleFX | Lighting & Post-Process |
| :---: | :---: | :---: |
| <img src="Media/Screenshots/Showcase_2D_Physics.png" alt="Physics" width="100%" /> | <img src="Media/Screenshots/Showcase_ParticleFX.png" alt="ParticleFX" width="100%" /> | <img src="Media/Screenshots/Showcase_Lighting_PostProcess.png" alt="Lighting and Post-Process" width="100%" /> |
| **Material** | **PCG** | **UI & HUD** |
| <img src="Media/Screenshots/Showcase_Material.png" alt="Material" width="100%" /> | <img src="Media/Screenshots/Showcase_PCG.png" alt="PCG" width="100%" /> | <img src="Media/Screenshots/Showcase_UI_HUD.png" alt="UI and HUD" width="100%" /> |

### 6. Branding (`/Branding`), Editor (`/Editor`) & Templates (`/Templates`)
Official TimeEngine icons, UI textures, font assets (`/Fonts`), and C++ scaffolding templates (`/Templates/CppClasses`, `.hpp.tpl` / `.cpp.tpl` used by `CppClassScaffolder` and the Editor's New C++ Class modal). The openable showcase project lives at `Samples/SampleShowcase/TScript/SampleShowcase.teproj`.
