# MaterialSystemPlugin User Guide

**Status:** Moved into Core Engine (no longer a separate plugin under `Plugins/Shipping/`)  
**Default Asset Extension:** `.teasset`  
**Core Guide:** [MaterialEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/Visual2D/MaterialEditor.md)

---

## 1. Plain-English Overview

> **Important (Source Audit):** `MaterialSystemPlugin` does **not** exist in `Plugins/Shipping/`. The Material System and its editors (`MaterialAssetEditor`, `MaterialModuleAssetEditor`, `MaterialInstanceAssetEditor`, and `MaterialParamCollectionAssetEditor`) are built directly into the **core engine** (`Engine/Source/Framework/Application/Source/Editor/MaterialAssetEditor.cpp`).

- **When to use it:** Whenever you want to create, edit, or instance materials and shader parameters — no plugin activation required.
- **Default Asset Extension:** `.teasset` (unified engine default).
- **Where to go for full documentation:** Open [MaterialEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/Visual2D/MaterialEditor.md).

---

## 2. Settings & Modes Permutation Matrix

Material authoring is handled by four core editors built into TimeEngine:

| If you want... | Use this Core Editor |
|---|---|
| Create a base material | `MaterialAssetEditor` |
| Build reusable material logic blocks | `MaterialModuleAssetEditor` |
| Override parameters for a specific object | `MaterialInstanceAssetEditor` |
| Share global parameters across many materials | `MaterialParamCollectionAssetEditor` |

For the complete permutation matrix, see [MaterialEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/Visual2D/MaterialEditor.md).

---

## 3. Step-by-Step Recipes

1. Open the **Content Browser** in TimeEngine.
2. Create a Material asset (default `.teasset`) directly — no plugin needed.
3. Follow the full recipes in [MaterialEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/Visual2D/MaterialEditor.md).

---

## 4. Common Mistakes & Troubleshooting

- **I can't find `MaterialSystemPlugin` in the Plugins folder:** That is normal — it is now part of the core engine, not a separate shipping plugin.
- **Looking for node/parameter help:** Check [MaterialEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/Visual2D/MaterialEditor.md).
