# Input System

TimeEngine's action-based input framework lives in `Engine/Source/Framework/Input/` and converts raw window keyboard, mouse, and gamepad events into prioritized named actions using pure-ECS state routing.

## Core Types

| Type | Header | Responsibility |
| :--- | :--- | :--- |
| **`Input`** | `Engine/Source/Framework/Input/Include/Input.hpp` | Low-level and routed gameplay input queries (`IsKeyPressed`, `IsGameplayKeyPressed`, `GetViewportMousePosition`, cursor lock modes, scroll delta). |
| **`InputRouting`** | `Engine/Source/Framework/Input/Include/InputRouting.hpp` | Stateless pure-ECS input routing & mapping evaluation system operating on `InputStateComponent` (prioritized surfaces, policies, processors, `InputMappingContext` stacks, and `UpdateMappings`). |
| **`InputAction`** | `Engine/Source/Framework/Input/Include/InputAction.hpp` | Named logical input (digital trigger or analog axis, e.g., `Jump`, `MoveHorizontal`, `UI_Back`). |
| **`InputMappingContext`** | `Engine/Source/Framework/Input/Include/InputMappingContext.hpp` | Maps physical keys/buttons/axes (`ActionKeyMapping`) to `InputAction` definitions; authored as a `.teasset` in the [Input Mapping Context Editor](/reference/asset-editors/gameplay-and-ai#input-mapping-context). |
| **`InputComponent`** | `Engine/Source/Framework/Input/Include/InputComponent.hpp` | Entity-level listener receiving bound action callbacks. |
| **`InputRemapper`** | `Engine/Source/Framework/Input/Include/InputRemapper.hpp` | Runtime keybinding override table plugged into `InputRouting::SetRemapper(...)`. |
| **`ShortcutManager`** | `Engine/Source/Framework/Input/Include/ShortcutManager.hpp` | Manages editor keyboard shortcuts across panels and modes. |

## Authoring an Input Mapping Context

1. Open or duplicate the sample asset at `Samples/SampleShowcase/TScript/Assets/Gameplay/NewInputMappingContext.teasset` (or create one in the **Content Browser**).
2. Double-click the asset to open **`InputMappingContextAssetEditor`**.
3. Define actions (e.g., `MoveLeft`, `MoveRight`, `Jump`, `UI_Back`) and assign physical keys, modifiers, and optional axis scale/deadzones.

![Input Mapping Context Editor](../../Resources/Media/EditorScreenshots/InputMappingContext.png)

## Prioritized Context Stacks

`InputRouting` allows multiple contexts to be active simultaneously with explicit integer priorities (higher values evaluate first):

```cpp
#pragma once
#include "InputRouting.hpp"

// Gameplay context at base priority
InputRouting::AddMappingContext(gameplayContext, 0);

// Push a higher-priority pause menu or dialogue context on top
InputRouting::AddMappingContext(menuContext, 10);

// Remove the overlay context when closing the menu
InputRouting::RemoveMappingContext(menuContext);
```

Priorities (`EInputPriority`) govern routing order from `System` (`1000`), `EditorUI` (`800`), `ClientUI` (`600`), `Gameplay` (`400`), down to `EditorViewport` (`200`), so menus, modal UI stacks (`UI_Back`), or dialogue branches cleanly consume input before base movement.

## Receiving Input in TScript

TScript classes receive input through two lifecycle callbacks dispatched by `TScriptInterpreter`:
- `on_input(bindings)` — receives the frame's `InputActionBinding` list (`actionName`, `isTriggered`, `axisValue`).
- `on_action(actionName, axisValue)` — fires directly when a specific named action triggers.

## Runtime Key Rebinding

Attach a custom `InputRemapper` via `InputRouting::SetRemapper(remapper)` to override default `InputMappingContext` bindings from user settings or `SaveGame` data without mutating authored `.teasset` files.
