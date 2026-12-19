# Skeletal2DPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Asset:** `.teskeleton` | **Path:** `Plugins/Experimental/Skeletal2DPlugin/`

Full 2D skeletal rigging, bone hierarchies, skinning, IK constraints, keyframe timeline animation, and Spine JSON import.

---

## For Designers

- **Asset Editor (`SkeletalAssetEditor`, `.teskeleton`) & Editor Mode (`SkeletalAnimationEditorMode`):**
  - Switch work modes (`SkeletalWorkMode`), select/move/rotate/scale bones with `SkeletalEditorTool` and `SkeletalGizmoMode`.
  - Animate bone tracks, easing curves (`EasingCurve`), and attachments in `SkeletalTimelinePanel`.
  - Import external Spine rigs via `SpineJsonImporter`.
- **Scene Components:** Attach `SkeletalMesh2DComponent` to render animated rigs and `BoneSocket2DComponent` to attach weapons/VFX to specific bones.

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `SkeletalDataAsset` & `SpineJsonImporter` | `.teskeleton` asset and Spine JSON importer |
| `BoneHierarchy`, `SkinTable`, `AnimationTrack` | Core skeleton data, attachments (`AttachmentType`), keyframe tracks |
| `SkeletalPoseEvaluator` & `IKConstraintSolver` | Runtime pose blending and bone IK solving |
| `SkeletalMesh2DComponent` & `BoneSocket2DComponent` | ECS `TComponent` rendering & socket attachment |
| `SkeletalAnimationGameplayLib` | `TFunctionLibrary` gameplay animation helpers |
| `SkeletalMCPTools` | MCP automation tools for skeletal rigs |
