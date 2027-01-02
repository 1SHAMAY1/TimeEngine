# Your First Project

This guide walks through launching **TimeEditor**, creating a project from a starter template, building a playable 2D scene, attaching a TScript behavior, and testing it in Play-in-Editor (PIE).

## 1. Launch TimeEditor

Start the built binary from your `Artifacts/Bin/` output directory (or press **F5** in Visual Studio / **Run** in Xcode with `TimeEditor` as the startup project):

```powershell
# Example on Windows MSVC
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe
```

You can also skip the Project Hub and open a project and scene directly:

```powershell
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe `
  --project Samples/SampleShowcase/TScript/SampleShowcase.teproj `
  --scene Samples/SampleShowcase/TScript/Assets/Scenes/MainScene.teasset
```

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/Editor_ProjectLauncher.png" alt="Project Launcher Hub" />
    <p><strong>Project Hub</strong> — Open recent workspaces such as <code>Samples/SampleShowcase/TScript/SampleShowcase.teproj</code>.</p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/Screenshots/screen/ProjectHub_CreateNewProject.png" alt="Create New Project Wizard" />
    <p><strong>Create New Project</strong> — Configure project location and scripting mode (TScript, C++, or Hybrid).</p>
  </div>
</div>

## 2. Sample Project (`SampleShowcase`)

The serialized showcase project lives at `Samples/SampleShowcase/TScript/` (ready to open directly in `TimeEditor` or pass to `--project`):

| Project | Directory | Layout & Purpose |
| :--- | :--- | :--- |
| **SampleShowcase** | `Samples/SampleShowcase/TScript/` | Complete serialized `.teasset` playground covering scenes, materials, UI, audio, VFX, PCG, data tables, gameplay assets, and scripts. |

C++ class scaffolding templates (`.hpp.tpl` / `.cpp.tpl`) live under `Resources/Templates/CppClasses/`.

You can also scaffold a project headlessly from the CLI:

```powershell
.\Scripts\Windows\TimeEngineCLI.bat project create MyFirstGame --template SampleShowcase --out ./MyFirstGame
```

## 3. Build a Minimal 2D Scene

Once your project opens in the workspace:

![TimeEditor Viewport and Scene Editor](../../Resources/Media/Screenshots/Editor_Viewport_Scene.png)

1. **Create a Floor Entity:**
   - Click **+ Add Entity** in **Scene Hierarchy** and name it `Floor`.
   - In **Properties**, set its `TransformComponent` position to `(0, -2, 0)` and scale to `(12, 1, 1)`.
   - Add a **`BoxComponent`** (or **`SpriteComponent`**) for visuals and a **`StaticBody2DComponent`** so dynamic objects collide with it.
2. **Create a Player Entity:**
   - Click **+ Add Entity** and name it `Player`.
   - Set its `TransformComponent` position to `(0, 2, 0)`.
   - Add **`SpriteComponent`** and assign a texture `.teasset` from `Samples/SampleShowcase/TScript/Assets/Textures/` via the **Content Browser**.
   - Add **`RigidBody2DComponent`** (default `BodyType` is `Dynamic`, `Mass` is `1.0`, `GravityScale` is `1.0`).
3. **Add a Camera:**
   - Ensure a camera entity exists with **`PlayerCameraComponent`** (`OrthographicSize = 5.0` by default).

## 4. Attach a TScript Behavior

Create a new `.teasset` script in your project's `Assets/Scripts/` folder (or inspect scripts under `Samples/SampleShowcase/TScript/Assets/Scripting/`). TScript files identify themselves on Line 1 with `// AssetType: TScript`:

```tscript
// AssetType: TScript
class SimpleMover

    TE_PROPERTY(float, move_speed, 5.0)
    TE_PROPERTY(float, bounce_height, 1.5)

    float m_elapsed = 0.0

    on_ready() {
        TE_CORE_INFO("SimpleMover ready.")
    }

    on_update(float dt) {
        m_elapsed += dt
        transform.position.x += move_speed * dt
    }
```

1. Select `Player` in **Scene Hierarchy**.
2. Add **`ScriptComponent`** in **Properties** and assign your script `.teasset`.
3. Any field declared with `TE_PROPERTY(...)` appears in **Properties** automatically.

## 5. Run Play-in-Editor (PIE)

1. Press **Ctrl+S** to save your scene (`.teasset`).
2. Click the **Play** button in the top toolbar to enter Play mode.
3. Open the **Console & Terminal** tab at the bottom of the workspace to confirm `SimpleMover ready.` is logged and inspect any warnings.
4. Click **Stop** before making permanent edits to the scene.

## Where to Go Next

- [Editor Workspace](/manual/editor-workspace) — Full tour of all editor panels, shortcuts, Action History, and `AssetEditorHost`.
- [Scenes & ECS](/manual/scenes-and-ecs) — Entity hierarchy, SubScenes, and scene serialization.
- [TScript Language Guide](/manual/scripting/tscript) — Full syntax, lifecycle events, and built-in functions.
- [Editor & Demo Showcase](/getting-started/showcase) — Pre-built scenes and video captures included in the repository.
