# Input System

TimeEngine's action-based input framework lives in `Engine/Source/Framework/Input/` and converts raw window keyboard, mouse, and gamepad events into prioritized named actions.

## Core Types

| Type | Header | Responsibility |
| :--- | :--- | :--- |
| **`InputSystem`** | `Engine/Source/Framework/Input/Include/InputSystem.hpp` | Singleton coordinator managing prioritized `InputMappingContext` stacks, evaluating mappings, and dispatching to registered `InputComponent` instances. |
| **`InputAction`** | `Engine/Source/Framework/Input/Include/InputAction.hpp` | Named logical input (digital trigger or analog axis, e.g., `Jump`, `MoveHorizontal`, `Interact`). |
| **`InputMappingContext`** | `Engine/Source/Framework/Input/Include/InputMappingContext.hpp` | Maps physical keys/buttons/axes (`ActionKeyMapping`) to `InputAction` definitions; authored as a `.teasset` in the [Input Mapping Context Editor](/reference/asset-editors/gameplay-and-ai#input-mapping-context). |
| **`InputComponent`** | `Engine/Source/Framework/Input/Include/InputComponent.hpp` | Entity-level listener receiving bound action callbacks. |
| **`InputRemapper`** | `Engine/Source/Framework/Input/Include/InputRemapper.hpp` | Runtime keybinding override table plugged into `InputSystem::SetRemapper(...)`. |
| **`InputRouter` & `ShortcutManager`** | `Engine/Source/Framework/Input/Include/InputRouter.hpp` · `ShortcutManager.hpp` | Routes input across UI/viewport focus layers and manages editor keyboard shortcuts. |

## Authoring an Input Mapping Context

1. Create an **InputMappingContext** `.teasset` in the **Content Browser** (see example in `Samples/SampleShowcase/TScript/Assets/Gameplay/`).
2. Double-click the asset to open **`InputMappingContextAssetEditor`**.
3. Define actions (e.g., `MoveLeft`, `MoveRight`, `Jump`) and assign physical keys, modifiers, and optional axis scale/deadzones.

![Input Mapping Context Editor](../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/InputMappingContext.png)

## Prioritized Context Stacks

`InputSystem` allows multiple contexts to be active simultaneously with explicit integer priorities:

```cpp
#pragma once
#include "InputSystem.hpp"

// Gameplay context at base priority
InputSystem::Get().AddMappingContext(gameplayContext, 0);

// Push a higher-priority pause menu or dialogue context on top
InputSystem::Get().AddMappingContext(menuContext, 10);

// Remove the overlay context when closing the menu
InputSystem::Get().RemoveMappingContext(menuContext);
```

Higher-priority contexts evaluate first, allowing menus, vehicle controls, or dialogue branches (such as `DialogueRunnerPlugin` `[InputAction]` triggers) to override base movement bindings cleanly.

## Receiving Input in TScript

TScript classes receive input through two lifecycle callbacks dispatched by `TScriptInterpreter`:
- `on_input(bindings)` — receives the frame's `InputActionBinding` list (`actionName`, `isTriggered`, `axisValue`).
- `on_action(actionName, axisValue)` — fires directly when a specific named action triggers.

## Runtime Key Rebinding

Attach a custom `InputRemapper` via `InputSystem::Get().SetRemapper(remapper)` to override default `InputMappingContext` bindings from user settings or `SaveGame` data without mutating authored `.teasset` files.
