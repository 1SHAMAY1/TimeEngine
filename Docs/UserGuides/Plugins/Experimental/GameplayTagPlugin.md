# GameplayTagPlugin User Guide

**Location:** `Plugins/Experimental/GameplayTagPlugin/`  
**Category:** Experimental Plugin (Hierarchical Gameplay Tags)  
**Status:** Active (plugin, project settings, and editor widgets)

---

## 1. Plain-English Overview

**GameplayTagPlugin** gives you **hierarchical labels** (like `State.Stunned`, `Damage.Fire`, or `Audio.Voice.Whisper`) that replace fragile raw strings and giant boolean lists.

- **When to use it:** Whenever you want clean, typo-safe labels for character states, damage types, abilities, or filtering (for example, `TextToAudioPlugin`'s `TTSGameplayTagFilter` integrates directly with tags).
- **Key parts in `src/`:** `GameplayTagPlugin`, `GameplayTagProjectSettings`, and `GameplayTagWidgets`.

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Use this |
|---|---|
| **Define & organize project tags** | `GameplayTagProjectSettings` (in Project Settings) |
| **Pick tags in the editor UI** | `GameplayTagWidgets` |
| **Filter TTS speech by gameplay tags** | Combine with `TextToAudioPlugin` (`TTSGameplayTagFilter`) |

---

## 3. Step-by-Step Recipes

### Recipe A: Organize Character State Tags
1. Enable `GameplayTagPlugin`.
2. Open **Project Settings** and configure your tag hierarchy (e.g., `State.Idle`, `State.Running`, `State.Stunned`).
3. Use `GameplayTagWidgets` in editor panels to assign tags cleanly without typos.

---

## 4. Common Mistakes & Troubleshooting

- **Tags don't show in dropdowns:** Confirm `GameplayTagPlugin` is enabled and tags are saved in `GameplayTagProjectSettings`.
