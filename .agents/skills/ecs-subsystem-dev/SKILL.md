---
name: ecs-subsystem-dev
description: >-
  Use this skill when creating or modifying ECS components, systems, scene serialization, or time-reversal deterministic state management in TimeEngine.
---

# ECS Subsystem Development Skill

This skill provides step-by-step procedures for building, registering, and managing Entity-Component System (ECS) components and systems while guaranteeing determinism for TimeEngine's core time-manipulation features.

---

## 1. When to Use

Activate this skill when:
* Adding new components to `Engine/Source/Runtime/Scene/Include/`.
* Writing or modifying scene systems (physics update, animation tick, camera control, rendering dispatch).
* Extending scene serialization and deserialization in `SceneSerializer` (`.teasset` format with Line-1 `Scene: <Name>` header).
* Implementing deterministic state-saving, rewinding, or time-branching mechanics.

---

## 2. Determinism & Time-Manipulation Requirements

TimeEngine's core differentiator is **deterministic simulation and time manipulation** (rewind, slow-motion, state-branching).

### Component Design Rules
1. **Serializable State Only**:
   * All data fields inside components must be serializable and state-pure.
   * Avoid raw pointers, OS handles, window pointers, or transient GPU resource pointers inside components.
   * If a component references external assets, store an asset UUID / handle (`uint64` or `UUID`) or a `TEString` asset path, not an active raw pointer.
2. **Deterministic Layout**:
   * Use fixed-size, predictable engine types: `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat`.
   * For dynamic data, use `TEArray<T>` or `TEString`.
3. **No Hidden State**:
   * Do not keep static or local-cache variables inside system tick functions that could diverge across rewound frames.

---

## 3. Creating a New Component

### Step 1: Pure-Data Component Definition
Define the component inside `Engine/Source/Runtime/Scene/Include/` with `#pragma once` at the very top. Components are **pure-data types** (no `TComponent` base class, zero `virtual` methods) stored in 16 KB SoA `Archetype` chunks:

```cpp
#pragma once

#include "ComponentRegistry.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "My Gameplay Component", Category = "Gameplay")
class MyGameplayComponent
{
public:
    GENERATED_BODY(MyGameplayComponent)

    TE_PROPERTY(DisplayName = "Health", Category = "Gameplay")
    float32 Health = 100.0f;

    TE_PROPERTY(DisplayName = "Label", Category = "Gameplay")
    TEString Label = "Default";
};
```

### Step 2: Automatic `TEHT` Registration & Side-Table Hooks
`TEHT` automatically generates `ComponentRegistry::Get().RegisterComponent<MyGameplayComponent>(...)` and registers all `TE_PROPERTY(...)` fields into `TEReflectionRegistry` and `ComponentRegistry`.
- Optional non-virtual helper methods (`OnPropertyChanged`, `OnDrawInspector`, `GetWorldVertices`, `ContainsPoint`, `CastsOcclusionShadow`, `OnInitialize`, `OnAttach`, `OnDetach`) are automatically wired into `ComponentRegistry` side-tables at registration time with zero vtable overhead.
- Never place `Public`, `Protected`, `Private`, or `Static` inside `TE_PROPERTY(...)` or `TE_FUNCTION(...)`.

### Step 3: Writing a System
Register pure ECS systems with `SystemScheduler` using `ComponentQuery<...>`:
```cpp
void UpdateMyGameplaySystem(EntityManager &em, float dt)
{
    ComponentQuery<TransformComponent, MyGameplayComponent> query(em);
    query.ForEach([dt](EntityID id, TransformComponent &tc, MyGameplayComponent &comp) {
        // deterministic per-entity update
    });
}
TE_REGISTER_SYSTEM("MyGameplaySystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateMyGameplaySystem)
```

---

## 4. Verification Workflow

1. **Rule Checker**:
   Verify that no STL headers, `std::` prefixes, or raw owning pointers exist:
   ```powershell
   .\ThirdParty\Premake\Windows\premake5.exe check-rules
   .\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
   .\ThirdParty\Premake\Windows\premake5.exe check-vendor-leakage
   ```
2. **Build Debug (MSVC & Clang Windows)**:
   ```powershell
   .\Scripts\Windows\MSVC\Build.bat Debug
   .\Scripts\Windows\Clang\Rebuild.bat Debug
   ```
3. **Run Automated Test Suite**:
   Execute the headless test runner to confirm scene serialization and deterministic ticking:
   ```powershell
   .\Scripts\Windows\RunTests.bat
   ```
