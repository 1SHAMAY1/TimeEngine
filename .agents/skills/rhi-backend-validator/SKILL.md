---
name: rhi-backend-validator
description: >-
  Use this skill when implementing, refactoring, or auditing graphics backends (Vulkan, DirectX 11, OpenGL 4.5+ DSA, Metal, OpenGLES 3.0) and enforcing strict RHI vendor isolation rules.
---

# RHI Backend Validator Skill

This skill provides step-by-step procedures for developing, updating, and verifying graphics hardware interfaces in TimeEngine while strictly enforcing vendor containment rules.

---

## 1. When to Use

Activate this skill when:
* Implementing or modifying graphics API abstractions (`RendererAPI`, `VertexBuffer`, `IndexBuffer`, `Framebuffer`, `Texture2D`, `Shader`).
* Adding rendering commands to `Renderer2D` or `Renderer3D`.
* Checking for vendor library leakage (`glad`, `vulkan`, `d3d11`, `metal`) into public headers or gameplay code.
* Investigating platform-specific graphics device initialization or pipeline state object (PSO) creation.

---

## 2. Architecture & Isolation Rules

TimeEngine strictly isolates all native graphics APIs behind clean abstract interfaces:

```
Renderer2D / Renderer3D / Client Code
                 │
                 ▼
         RendererAPI (Abstract Interface)
                 │
  ┌──────────────┼──────────────┬──────────────┬──────────────┐
  ▼              ▼              ▼              ▼              ▼
OpenGL 4.5    Vulkan 1.3    DirectX 11       Metal       OpenGL ES 3.0
(glad.h)      (vulkan.h)    (d3d11.h)     (Metal.h)      (gl3.h)
```

### Strict Isolation Rules (Enforced by Premake Checker)
* **OpenGL / GLAD (`TE_VND03`)**: May ONLY be included inside `Engine/Source/Runtime/RHI/Source/OpenGL/` (and OpenGL platform implementations).
* **Vulkan / Volk (`TE_VND05`)**: May ONLY be included inside `Engine/Source/Runtime/RHI/Source/Vulkan/`.
* **DirectX 11 (`TE_VND06`)**: May ONLY be included inside `Engine/Source/Runtime/RHI/Source/DirectX11/`.
* **Metal (`TE_VND07`)**: May ONLY be included inside `Engine/Source/Runtime/RHI/Source/Metal/`.
* **GLFW (`TE_VND02`)**: May ONLY be included inside `Engine/Source/Runtime/Window/`.
* **UI Isolation (`TE_VND08`, `TE_VND11`)**: Never include UI vendor headers (`imgui.h`, `forgeui.h`) inside RHI code. UI communicates solely through `UIEngine`/`UIAPI`.

---

## 3. Implementation Guidelines

1. **Smart Pointer Usage**:
   * All RHI resources (Buffers, Pipelines, Textures, Shaders) must be created via `CreateRef<T>(...)` or `CreateScope<T>(...)`.
   * Return `TERef<VertexBuffer>`, `TERef<IndexBuffer>`, `TERef<Framebuffer>`.
2. **Container Types**:
   * Buffer layouts and element descriptors must use `TEArray<BufferElement>` instead of `std::vector`.
   * String identifiers must use `TEString` or `TEStringView`.
3. **Engine Numerics & Casts**:
   * Use exact-width types: `uint32`, `uint64`, `int32`, `float32`.
   * Use `TECast<To>(from)` for conversions between engine scalar types and graphics API enum types.

---

## 4. Verification Workflow

1. **Vendor Leakage Check**:
   Verify that no vendor headers leaked outside their permitted backend boundaries:
   ```powershell
   .\ThirdParty\Premake\Windows\premake5.exe check-vendor-leakage
   ```
2. **Types & Memory Safety Check**:
   Ensure all allocations and container usages adhere to TimeEngine rules:
   ```powershell
   .\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
   ```
3. **Build Verification**:
   Compile the engine with the target graphics API to verify symbol linking:
   ```powershell
   .\Scripts\Windows\MSVC\Build.bat Debug
   ```
