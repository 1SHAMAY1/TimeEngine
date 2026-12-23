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
Core engine `.te*` / `.teasset` starter assets organized by subsystem (plugin-specific `.teasset` libraries and plugin showcases live inside `Plugins/<Category>/<PluginName>/Resources/`):
- **Audio (`/Assets/Audio`)** — child `.teaudiobus` mixers (under built-in `Master`) and spatial & non-spatial `.teaudio` cues
- **Sprites (`/Assets/Sprites`)**, **Animations (`/Assets/Animations`)**, & **Tilesets (`/Assets/Tilesets`)** — `.tetexture`, `.tesheet`, `.tesprite`, `.teflipbook`, `.teanimstate`, and `.tetileset` wired to `StandardAssets/Mannequin2D/` and starter collectibles/terrain
- **Materials (`/Assets/Materials`)** — 2D sprite, post-process, parameter collection, and module `.teasset` presets (`Mat_*`, `PP_*`, `MPC_*`, `Modules/`)
- **Input (`/Assets/Input`)**, **Game (`/Assets/Game`)**, & **AI (`/Assets/AI`)** — `.teimc`, `.tegamemanager`, `.teplayer`, `.tecontroller`, `.temovemode`, and `.testatetree`
- **Data (`/Assets/Data`)** & **UI (`/Assets/UI`)** — `.tedataasset`, `.tedatatable`, `.testringtable`, `.tesave`, and `.teui` canvases
- **Showcase Scenes (`/Assets/Scenes`)** — ready-to-open `.tescene` demos (`Showcase_2D_BasicLighting`, `Showcase_2D_Physics`, `Showcase_2D_SpatialAudio`, `Showcase_2D_Platformer_Playground`, `Showcase_2D_UI_HUD`)

### 3. Standard Assets (`/StandardAssets`)
Neutral articulated pixel-art `Mannequin2D` character sheets (`32×32` cells) for SideScroller and TopDown prototyping.

### 4. Curated TScripts (`/Scripts`)
10 modern `.tscript` components using the current `TComponent` / `T_REGISTER_PROPERTY` API. See [`Scripts/README.md`](Scripts/README.md).

### 5. Branding (`/Branding`) & Editor (`/Editor`)
Official TimeEngine icons, UI textures, and font assets (`/Fonts`).
