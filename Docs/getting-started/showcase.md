# Editor & Demo Showcase

All showcase scenes are stored in `Resources/Assets/Scenes/` as `.teasset` files and can be opened directly in `TimeEditor` using the `SampleShowcase` template project. All screenshots and recordings below are referenced directly from `Resources/Media/`.

## TimeEditor Workspace

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Editor_SplashScreen.png" alt="Splash Screen and Plugin Bootstrapper" />
    <p><strong>Splash Screen &amp; Bootstrapper</strong> — Initializes core systems, RHI, and discovered plugins.</p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Editor_ProjectLauncher.png" alt="Project Launcher Hub" />
    <p><strong>Project Launcher Hub</strong> — Create projects from templates or reopen recent workspaces.</p>
  </div>
</div>

![TimeEditor Viewport and 2D Scene Editor](../../Resources/Media/Screenshots/Editor_Viewport_Scene.png)

## 2D Engine Showcases

### 2D Physics Arena (Velox XPBD)

Scene: `Resources/Assets/Scenes/Showcase_2D_Physics.teasset`

![Showcase 2D Physics](../../Resources/Media/Screenshots/Showcase_2D_Physics.png)

<video controls muted playsinline preload="metadata">
  <source src="../../Resources/Media/Recordings/Showcase_2D_Physics.mp4" type="video/mp4" />
</video>

### 2D Platformer Playground

Scene: `Resources/Assets/Scenes/Showcase_2D_Platformer_Playground.teasset`

![Showcase 2D Platformer](../../Resources/Media/Screenshots/Showcase_2D_Platformer.png)

<video controls muted playsinline preload="metadata">
  <source src="../../Resources/Media/Recordings/Showcase_2D_Platformer.mp4" type="video/mp4" />
</video>

### 2D Lighting & Post-Process

Scene: `Resources/Assets/Scenes/Showcase_2D_BasicLighting.teasset`

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Showcase_2D_BasicLighting.png" alt="Showcase 2D Basic Lighting" />
    <p><strong>Basic 2D Lighting</strong> — Point, spot, and gradient ambient lighting.</p>
    <video controls muted playsinline preload="metadata">
      <source src="../../Resources/Media/Recordings/Showcase_2D_BasicLighting.mp4" type="video/mp4" />
    </video>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Showcase_2D_Lighting_PostProcess.png" alt="Showcase 2D Lighting and Post-Process" />
    <p><strong>Lighting &amp; Post-Process Stack</strong> — 2D lights combined with post-process materials.</p>
    <video controls muted playsinline preload="metadata">
      <source src="../../Resources/Media/Recordings/Showcase_2D_Lighting_PostProcess.mp4" type="video/mp4" />
    </video>
  </div>
</div>

### Spatial Audio & UI / HUD Overlay

Scenes: `Resources/Assets/Scenes/Showcase_2D_SpatialAudio.teasset` and `Resources/Assets/Scenes/Showcase_2D_UI_HUD.teasset`

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Showcase_2D_SpatialAudio.png" alt="Showcase 2D Spatial Audio" />
    <p><strong>2D Spatial Audio</strong> — Distance-attenuated <code>AudioSource2DComponent</code> emitters and buses.</p>
    <video controls muted playsinline preload="metadata">
      <source src="../../Resources/Media/Recordings/Showcase_2D_SpatialAudio.mp4" type="video/mp4" />
    </video>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Showcase_2D_UI_HUD.png" alt="Showcase 2D UI and HUD" />
    <p><strong>UI &amp; HUD Overlay</strong> — <code>CanvasLayerComponent</code>, 9-slice widgets, and DPI scaling.</p>
    <video controls muted playsinline preload="metadata">
      <source src="../../Resources/Media/Recordings/Showcase_2D_UI_HUD.mp4" type="video/mp4" />
    </video>
  </div>
</div>

### Procedural Content Generation (Experimental `PCGPlugin`)

![Showcase PCG 2D](../../Resources/Media/Screenshots/Showcase_PCG_2D.png)

<video controls muted playsinline preload="metadata">
  <source src="../../Resources/Media/Recordings/Showcase_PCG_2D.mp4" type="video/mp4" />
</video>

## Running a Showcase Headlessly

Use `--headless --play` with `--record` to capture your own MP4 from any showcase scene:

```powershell
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe `
  --headless --play `
  --project Resources/Templates/SampleShowcase/SampleShowcase.teproj `
  --scene Resources/Assets/Scenes/Showcase_2D_Physics.teasset `
  --record Saved/Recordings/physics_capture.mp4 `
  --record-fps 30 --quit-after 310
```
