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

### 2. Starter Engine Assets (`/Assets`)
Core engine `.teasset` starter assets organized by subsystem (detected via Line-1 `<AssetType>: <Name>` or `// AssetType: <Type>`; plugin-specific `.teasset` libraries and plugin showcases live inside `Plugins/<Category>/<PluginName>/Resources/`):
- **Audio (`/Assets/Audio`)** — child `AudioBusAsset` mixers (under built-in `Master`) and spatial & non-spatial `AudioClip` cues (`.teasset`)
- **Sprites (`/Assets/Sprites`)**, **Animations (`/Assets/Animations`)**, & **Tilesets (`/Assets/Tilesets`)** — `Texture2D`, `SpriteSheet`, `Sprite`, `FlipBook`, `AnimStateMachine`, and `TileSet` `.teasset` files wired to `StandardAssets/Mannequin2D/` and starter collectibles/terrain
- **Materials (`/Assets/Materials`)** — 2D sprite, post-process, parameter collection, and module `.teasset` presets (`Mat_*`, `PP_*`, `MPC_*`, `Modules/`)
- **Input (`/Assets/Input`)**, **Game (`/Assets/Game`)**, & **AI (`/Assets/AI`)** — `InputMappingContext`, `GameManagerAsset`, `PlayerAsset`, `PlayerControllerAsset`, `MovementModeAsset`, and `StateTree` `.teasset` files
- **Data (`/Assets/Data`)** & **UI (`/Assets/UI`)** — `DataAsset`, `DataTable`, `StringTable`, `SaveGame`, and `UIAsset` canvases (`.teasset`)
- **Showcase Scenes (`/Assets/Scenes`)** — ready-to-open `.teasset` demos (`Showcase_2D_BasicLighting`, `Showcase_2D_Physics`, `Showcase_2D_SpatialAudio`, `Showcase_2D_Platformer_Playground`, `Showcase_2D_UI_HUD`)

### 3. Standard Assets (`/StandardAssets`)
Neutral articulated pixel-art `Mannequin2D` character sheets (`32×32` cells) for SideScroller and TopDown prototyping.

### 4. Curated TScripts (`/Scripts`)
10 modern TScript `.teasset` scripts (`// AssetType: TScript`) using TimeEngine's pure-data ECS & `TE_PROPERTY` API. See [`Resources/Scripts/README.md`](Scripts/README.md).

### 5. Media (`/Media`)
Captured showcase media referenced by `README.md` and [`Docs/getting-started/showcase.md`](../Docs/getting-started/showcase.md):
- **Screenshots (`/Media/Screenshots`)** — upright PNG captures of the editor and sample showcase scenes
- **EditorScreenshots (`/Media/EditorScreenshots`)** — backend-grouped Asset Editor captures (`OpenGL/`, `DX11/`) organized into `TScript/`, `Graph/`, and `OtherEditors/`
- **Recordings (`/Media/Recordings`)** — 10-second 30 fps H.264 MP4 gameplay recordings (`Showcase_2D_Physics.mp4` is featured in `README.md`)

| Physics | Platformer | PCG |
| :---: | :---: | :---: |
| <img src="Media/Screenshots/Showcase_2D_Physics.png" alt="Physics" width="100%" /> | <img src="Media/Screenshots/Showcase_2D_Platformer.png" alt="Platformer" width="100%" /> | <img src="Media/Screenshots/Showcase_PCG_2D.png" alt="PCG" width="100%" /> |
| **Basic Lighting** | **Lighting & Post-Process** | **Spatial Audio** |
| <img src="Media/Screenshots/Showcase_2D_BasicLighting.png" alt="Basic Lighting" width="100%" /> | <img src="Media/Screenshots/Showcase_2D_Lighting_PostProcess.png" alt="Lighting and Post-Process" width="100%" /> | <img src="Media/Screenshots/Showcase_2D_SpatialAudio.png" alt="Spatial Audio" width="100%" /> |

### 6. Branding (`/Branding`), Editor (`/Editor`) & Templates (`/Templates`)
Official TimeEngine icons, UI textures, font assets (`/Fonts`), and project templates (`/Templates`):
- **`/Templates/SampleShowcase`** — the curated starter template with its directly openable `TScript/` variant (`SampleShowcase.teproj`, `Assets/`, and `Config/`).
- **`/Templates/CppClasses`** — `.hpp.tpl` / `.cpp.tpl` scaffolding templates used by `CppClassScaffolder` and the Editor's New C++ Class modal.
