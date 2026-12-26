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

### Step 1: Component Definition
Define the component inside `Engine/Source/Runtime/Scene/Include/` with `#pragma once` at the very top:

```cpp
#pragma once

#include "EngineTypes/TEString.hpp"
#include "Math/MathUtils.hpp"

struct MyGameplayComponent
{
    TEVector position = { 0.0f, 0.0f, 0.0f };
    TEFloat32 health = 100.0f;
    TEString tag = "Default";

    MyGameplayComponent() = default;
    MyGameplayComponent(const MyGameplayComponent&) = default;
};
```

### Step 2: Component Registration
Register the component using `T_REGISTER_COMPONENT` so the editor and scene serializer can inspect and persist it.

### Step 3: Serialization Support
Add the component's serialization and deserialization logic in `SceneSerializer.cpp`:
* Read and write using `TEFileSystem` streams or JSON/YAML engine serializers.
* Always use `TEString` for string serialization.

---

## 4. Verification Workflow

1. **Rule Checker**:
   Verify that no STL headers, `std::` prefixes, or raw pointers exist in the component:
   ```powershell
   .\ThirdParty\Premake\Windows\premake5.exe check-rules
   ```
2. **Build Debug**:
   Compile the engine to verify clean template instantiation:
   ```powershell
   .\Scripts\Windows\MSVC\BuildDebug.bat
   ```
3. **Run Automated Test Suite**:
   Execute the headless test runner to confirm scene serialization and deterministic ticking:
   ```powershell
   .\Scripts\Windows\RunTests.bat
   ```
