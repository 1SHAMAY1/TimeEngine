# Experimental Plugin Stubs & Scaffolds

> **Honest Status:** All **10 plugins** listed on this page are **early-stage scaffolds / stubs** under `Plugins/Experimental/`. They load cleanly via `IPlugin` (`TE_REGISTER_PLUGIN`), draw a thumbnail icon, and in some cases declare starter component classes or unit test placeholders — **none of them currently contain finished runtime features for end users.**

---

## Summary Table (Source-Verified)

| Plugin | Status | Real Classes / Files in `src/` | Implemented vs. TODO |
|---|---|---|---|
| **AdaptiveDifficultyPlugin** | Scaffold + Test Placeholder | `AdaptiveDifficultyPlugin`, `DifficultyControllerComponent` (`PlayerMetrics`, `RecordDeath()`, `RecordDamageDealt()`, `RecordDamageTaken()`, `Update()`, multiplier getters) | `RecordDeath`, `RecordDamageDealt`, `RecordDamageTaken` increment metrics; multipliers compute from `CurrentDifficulty`. `OnLoad`/`OnUnload` and `Update()` (PID step) are `TODO`. Registers unit test `AdaptiveDifficulty/DDAScalingCurves`. |
| **AdaptiveMusicPlugin** | Scaffold | `AdaptiveMusicPlugin`, `AdaptiveMusicComponent` (`TensionLevel`, `SetTension()`) | `SetTension` assigns `TensionLevel`; smooth crossfade and `OnLoad`/`OnUnload` registration are `TODO`. |
| **AnalyticsHeatmapPlugin** | Scaffold | `AnalyticsHeatmapPlugin`, `AnalyticsRecorderComponent` | Component class and plugin shell exist; `OnLoad`/`OnUnload` and runtime recording logic are `TODO` scaffolds. |
| **CheatDetectionPlugin** | Minimal Stub | `CheatDetectionPlugin` only (no component files) | Only `OnLoad`, `OnUnload`, metadata getters, and `DrawThumbnail`. |
| **LLMDialoguePlugin** | Minimal Stub | `LLMDialoguePlugin` only (no component files) | Only `OnLoad`, `OnUnload`, metadata getters, and `DrawThumbnail`. |
| **MLLevelGenPlugin** | Scaffold | `MLLevelGenPlugin`, `Nodes/PCGMLWFCNode.hpp` | Plugin shell and node header exist; `OnLoad`/`OnUnload` and runtime generation logic are stubs. |
| **MotionMatchingPlugin** | Scaffold | `MotionMatchingPlugin`, `Components/MotionMatchingComponent` | Plugin shell and component header/source exist; `OnLoad`/`OnUnload` and runtime matching logic are stubs. |
| **NeuralAIPlugin** | Scaffold | `NeuralAIPlugin`, `Inference/TinyNNInference.hpp`, `Tasks/STNeuralActionTask` | Plugin shell, inference header, and StateTree task scaffold exist; `OnLoad`/`OnUnload` and inference logic are stubs. |
| **PhysicsSurrogatePlugin** | Scaffold | `PhysicsSurrogatePlugin`, `PhysicsSurrogateComponent` (`Damping = 0.95f`, `Elasticity = 0.8f`, `OnUpdate(float dt)`) | Properties are declared; `OnLoad`/`OnUnload` and `OnUpdate` (predict secondary vertex displacement) are `TODO`. |
| **TextureUpscalerPlugin** | Minimal Stub | `TextureUpscalerPlugin` only (no component/action files) | Only `OnLoad`, `OnUnload` (`TODO: Register Editor Upscale Action`), metadata getters, and `DrawThumbnail`. |

---

## Guidance for Users & Contributors

### For Game Designers / End Users
- **Do not rely on these 10 plugins yet** for production gameplay features — they will not automatically adjust difficulty, crossfade music, upscale textures, generate levels, run LLM dialogue, or detect cheats.
- If you need working features today, use the **Shipping plugins** (DialogueRunner, Lighting2D, MCP, SpriteEditor) or the core Asset Editors under [Asset Editors](../../UserGuide.md).

### For Contributors
Each plugin folder under `Plugins/Experimental/<PluginName>/` already includes:
1. `<PluginName>.teplugin` manifest file
2. `ARCHITECTURE.md` design notes
3. `Resources/Icons/PluginIcon.png`
4. `src/<PluginName>.hpp` & `.cpp` registered via `TE_REGISTER_PLUGIN(...)`

To turn any stub into a working plugin:
1. Implement real registration in `OnLoad()` and cleanup in `OnUnload()`.
2. Fill in the `TODO` methods in its component / task / node classes.
3. Add or expand unit tests inside `RegisterTests()`.
