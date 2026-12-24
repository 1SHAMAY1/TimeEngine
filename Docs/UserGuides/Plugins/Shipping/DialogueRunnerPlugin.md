# DialogueRunnerPlugin User Guide

**Location:** `Plugins/Shipping/DialogueRunnerPlugin/`  
**Category:** Shipping Plugin (Dialogue)  
**Status:** Placeholder DLL (not yet implemented in code)

---

## 1. Plain-English Overview

> **Important (Source Audit):** As of the current codebase, `Plugins/Shipping/DialogueRunnerPlugin/src/DialoguePluginEntry.cpp` is only a **placeholder entry point** (`DllMain` only) so the DLL links cleanly. It does not currently register runtime dialogue nodes, editor panels, or asset types.

- **When to use it:** Not yet ready for production dialogue trees. If you need AI/LLM-driven dialogue experiments, check `Plugins/Experimental/LLMDialoguePlugin/`. For storing localized dialogue text today, use the core **StringTable** editor ([StringTableEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/DataAndScripting/StringTableEditor.md)).
- **Default Asset Extension:** None registered yet (unified engine default for future data assets is `.teasset`).

---

## 2. Settings & Modes Permutation Matrix

Because `DialogueRunnerPlugin` is currently a placeholder stub, there are **no configurable settings or modes** exposed by the plugin yet.

| Feature | Current Status | Recommended Alternative Today |
|---|---|---|
| Dialogue text storage | Not implemented in plugin | Use core **StringTable** (`.teasset` / `.testringtable`) |
| Dialogue branching / data | Not implemented in plugin | Use core **DataTable** or **DataAsset** |
| Experimental AI dialogue | Not in shipping plugin | Check `Plugins/Experimental/LLMDialoguePlugin/` |

---

## 3. Step-by-Step Recipes

### Recipe A: Store Dialogue Lines Today (Without Waiting on the Plugin)
1. Create a **StringTable** asset in the Content Browser.
2. Add keys like `NPC_GREETING_01` and `NPC_FAREWELL_01`.
3. Look up those keys from your gameplay script or UI.

---

## 4. Common Mistakes & Troubleshooting

- **I enabled `DialogueRunnerPlugin` but no new menu or asset appeared:** This is expected — the plugin DLL currently contains only a placeholder `DllMain`.
- **Where are the dialogue docs?** For current text/table workflows, see [DataAndScripting.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/DataAndScripting.md).
