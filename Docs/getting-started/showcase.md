# Editor & Demo Showcase

All showcase scenes are stored in `Samples/SampleShowcase/TScript/Assets/Scenes/` as `.teasset` files and can be opened directly in `TimeEditor` using `Samples/SampleShowcase/TScript/SampleShowcase.teproj`. All screenshots and recordings below are referenced directly from `Resources/Media/`.

## TimeEditor Workspace

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Editor_SplashScreen.png" alt="Splash Screen and Plugin Bootstrapper" />
    <p><strong>Splash Screen &amp; Bootstrapper</strong> — Initializes core systems, RHI, and discovered plugins.</p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Editor_ProjectLauncher.png" alt="Project Launcher Hub" />
    <p><strong>Project Launcher Hub</strong> — Reopen recent workspaces or start a new project.</p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/screen/ProjectHub_CreateNewProject.png" alt="Create New Project Dialog" />
    <p><strong>Create New Project</strong> — Choose project directory and TScript, C++, or Hybrid workflow.</p>
  </div>
</div>

![TimeEditor Viewport and 2D Scene Editor](../../Resources/Media/Screenshots/Editor_Viewport_Scene.png)

## 2D Engine Showcases

### 2D Physics Arena (Velox XPBD)

Scene: `Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset`

![Showcase 2D Physics](../../Resources/Media/Screenshots/Showcase_2D_Physics.png)

<video controls muted playsinline preload="metadata">
  <source src="../../Resources/Media/Recordings/Showcase_2D_Physics.mp4" type="video/mp4" />
</video>

### ParticleFX Showcase (Experimental `ParticleFXPlugin`)

Scene: `Samples/SampleShowcase/TScript/Assets/Scenes/ParticleShowcase.teasset`

![Showcase ParticleFX](../../Resources/Media/Screenshots/Showcase_ParticleFX.png)

<video controls muted playsinline preload="metadata">
  <source src="../../Resources/Media/Recordings/Showcase_ParticleFX.mp4" type="video/mp4" />
</video>

### 2D Lighting & Post-Process

Scene: `Samples/SampleShowcase/TScript/Assets/Scenes/Lighting2DShowcase.teasset`

![Showcase Lighting and Post-Process](../../Resources/Media/Screenshots/Showcase_Lighting_PostProcess.png)

### Material System Showcase

Scene: `Samples/SampleShowcase/TScript/Assets/Scenes/MaterialShowcase.teasset`

![Showcase Material](../../Resources/Media/Screenshots/Showcase_Material.png)

### Procedural Content Generation (Experimental `PCGPlugin`)

Scene: `Samples/SampleShowcase/TScript/Assets/Scenes/PCG.teasset`

![Showcase PCG](../../Resources/Media/Screenshots/Showcase_PCG.png)

### Pure-ECS UI & HUD Showcase

Scene: `Samples/SampleShowcase/TScript/Assets/Scenes/UIShowcase.teasset`

![Showcase UI and HUD](../../Resources/Media/Screenshots/Showcase_UI_HUD.png)

The `SampleShowcase` project ships a self-contained pure-ECS UI pack under:
- **`Samples/SampleShowcase/TScript/Assets/UI/`** — **70 `.teasset` files** covering `_Shared/` (`25`: 8 self-contained font families / 32 files, 5 `ViewModelAsset` files, 4 themes linked to `Materials/UI/`), `Widgets/` (`14` composable `W_*.teasset` sub-widgets without nested `HUDCanvasComponent`), `HUD/` (`5`), `Menus/` (`6`), `Inventory/` (`4`), `Combat/` (`4`), `Dialogue/` (`4`), `Overlays/` (`5`), and `Demos/` (`3`: including `UI_Showcase_Shell`).
- **`Samples/SampleShowcase/TScript/Assets/Textures/UI/`** — **34 PNG + `.teasset` pairs** for frames, 3-state buttons, controls, gauges, and icons.

See [UI & HUD](/manual/ui-and-hud) for the component, pipeline, and threading guide.

## Running a Showcase Headlessly

Use `--headless --play` with `--record` to capture your own MP4 from any showcase scene:

```powershell
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe `
  --headless --play `
  --project Samples/SampleShowcase/TScript/SampleShowcase.teproj `
  --scene Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset `
  --record Saved/Recordings/physics_capture.mp4 `
  --record-fps 30 --quit-after 310
```
