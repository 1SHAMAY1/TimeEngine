# Skeletal2DPlugin User Guide

**Location:** `Plugins/Experimental/Skeletal2DPlugin/`  
**Category:** Experimental Plugin (2D Skeletal Animation)  
**Status:** Active (implemented in C++ with editor mode, timeline, Spine JSON importer, and runtime components)

---

## 1. Plain-English Overview

**Skeletal2DPlugin** lets you animate 2D characters using **bones, hierarchies, skins, and IK constraints** instead of drawing every frame as a separate sprite. You can even import **Spine JSON** files directly.

- **When to use it:** When you want smooth, lightweight 2D cutout/bone animations, swappable skins, or weapons/hats attached to bone sockets.
- **Key parts in `src/`:**
  - `SkeletalDataAsset` & `SpineJsonImporter` (assets & import)
  - `SkeletalMesh2DComponent` & `BoneSocket2DComponent` (runtime components)
  - `BoneHierarchy`, `AnimationTrack`, `SkinTable`, `IKConstraint`, `SkeletalPoseEvaluator`
  - `SkeletalAnimationEditorMode` & `SkeletalTimelinePanel` (in-editor authoring)
  - `SkeletalAnimationGameplayLib` (gameplay helpers)

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Use this class / asset | Key Purpose |
|---|---|---|
| **Import an existing Spine 2D character** | `SpineJsonImporter` -> `SkeletalDataAsset` | Loads Spine JSON skeletons into TimeEngine |
| **Display & animate a skeletal character** | `SkeletalMesh2DComponent` | Evaluates `SkeletalPoseEvaluator` tracks at runtime |
| **Attach a sword, hat, or VFX to a hand/head** | `BoneSocket2DComponent` | Follows a named bone's transform automatically |
| **Swap outfits/colors at runtime** | `SkinTable` | Maps alternate visual skins onto the same skeleton |
| **Keep feet planted or bend limbs naturally** | `IKConstraint` | Applies 2D inverse kinematics on bone chains |
| **Edit keyframes visually** | `SkeletalAnimationEditorMode` + `SkeletalTimelinePanel` | In-editor bone gizmos and timeline scrubbing |

---

## 3. Step-by-Step Recipes

### Recipe A: Add a Skeletal 2D Character to a Scene
1. Enable `Skeletal2DPlugin`.
2. Import your Spine JSON (or author a `SkeletalDataAsset`).
3. Create an entity and add `SkeletalMesh2DComponent`.
4. To attach a weapon to a hand bone, add a child entity with `BoneSocket2DComponent` targeting that bone name.

---

## 4. Common Mistakes & Troubleshooting

- **Attached prop floats in the wrong place:** Verify the bone name in `BoneSocket2DComponent` matches the skeleton's bone hierarchy **exact case**.
- **Timeline changes don't show in Play mode:** Make sure you save the `SkeletalDataAsset` before pressing Play.
- **Spine import missing textures:** Confirm atlas/sprite paths exist alongside the imported JSON.
