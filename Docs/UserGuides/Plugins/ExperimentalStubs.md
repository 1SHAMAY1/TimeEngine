# Experimental Stub & Prototype Plugins

> **Status:** `Experimental - Stub` (38–102 LOC each)  
> These 10 plugins provide initial `IPlugin` scaffolding, ECS component stubs, or single-node prototypes. None have dedicated asset editors yet.

---

| Plugin | LOC | Exposed Classes / Components | Notes / Current Scope |
|---|---|---|---|
| **AdaptiveDifficultyPlugin** | 100 | `DifficultyControllerComponent` (`CurrentDifficulty`, `TargetKDTRatio`), `PlayerMetrics` | Component & metric struct scaffold |
| **AdaptiveMusicPlugin** | 93 | `AdaptiveMusicComponent` (`CalmStem`, `TenseStem`, `ActionStem`, `TensionLevel`) | Multi-stem asset handle component stub |
| **AnalyticsHeatmapPlugin** | 102 | `AnalyticsRecorderComponent`, `AnalyticsDataPoint` | Position/event recording component stub |
| **CheatDetectionPlugin** | 57 | `CheatDetectionPlugin` (`IPlugin`) | Plugin entry-point scaffold only |
| **LLMDialoguePlugin** | 39 | `LLMDialoguePlugin` (`IPlugin`) | Plugin entry-point scaffold only |
| **MLLevelGenPlugin** | 57 | `PCGMLWFCNode` (`: PCGNode`), `MLLevelGenPlugin` | Prototype WFC node for `PCGPlugin` |
| **MotionMatchingPlugin** | 92 | `MotionMatchingComponent` (`AnimationDatabase`, `BlendTime`), `UnifiedPoseFeature` | Component & pose feature struct stub |
| **NeuralAIPlugin** | 97 | `TinyNNInference`, `STNeuralActionTask` (`: IStateTask`) | Minimal neural inference helper + `StateTree` task prototype |
| **PhysicsSurrogatePlugin** | 63 | `PhysicsSurrogateComponent` (`Damping`, `Elasticity`) | Component property scaffold |
| **TextureUpscalerPlugin** | 38 | `TextureUpscalerPlugin` (`IPlugin`) | Plugin entry-point scaffold only |
