# GameplayTagPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Path:** `Plugins/Experimental/GameplayTagPlugin/`

Hierarchical dot-delimited gameplay tags (e.g., `State.Combat.Stunned`, `Audio.VO.Boss`) for decoupled gameplay queries, filtering, and cross-plugin integration.

---

## For Designers

- **Tag Manager (`GameplayTagManagerLayer`):** Create, rename, audit, and validate hierarchical tag trees in-editor with severity diagnostics (`Severity`).
- **Settings:** Configure tag sources in **Project Settings -> Gameplay Tags** (`GameplayTagProjectSettings`).
- **Scene Setup:** Add `GameplayTagComponent` to any entity and assign tags using the searchable tag picker widgets (`GameplayTagWidgets`).

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `GameplayTag` (`GameplayTag.hpp`) | Immutable hierarchical tag identifier |
| `GameplayTagContainer` (`GameplayTagContainer.hpp`) | Fast set/query container (`HasTag`, `HasAny`, `HasAll`, parent matching) |
| `GameplayTagComponent` (`GameplayTagComponent.hpp`) | ECS `TComponent` storing an entity's active tags |
| `GameplayTagManager` (`GameplayTagManager.hpp`) | Global tag registry and validation manager |
| `GameplayTagWidgets` (`GameplayTagWidgets.hpp`) | Reusable `TimeGUI` tag selector widgets for custom editors |
