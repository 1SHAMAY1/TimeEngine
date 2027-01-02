---
name: shader-pipeline
description: >-
  Use this skill when authoring, compiling, validating, or modifying shaders (GLSL, HLSL, SPIR-V, DXIL) across TimeEngine RHI backends (OpenGL, Vulkan, DirectX 11, Metal).
---

# Shader Pipeline Skill

This skill provides step-by-step procedures for writing, validating, cross-compiling, and binding shaders within TimeEngine's multi-backend Rendering Hardware Interface (RHI).

---

## 1. When to Use

Activate this skill when:
* Creating new shader programs or editing existing vertex, fragment, geometry, or compute shaders.
* Cross-compiling shader sources to intermediate representations (SPIR-V for Vulkan, DXIL/DXBC for DirectX 11, MSL for Metal).
* Adding shader uniform buffers, push constants, or descriptor set layouts to `Shader.hpp`.
* Debugging shader compilation errors or reflection mismatches across different graphics backends.

---

## 2. TimeEngine Shader Architecture

TimeEngine abstracts shader operations behind the `Shader` class defined in [`Engine/Source/Runtime/RHI/Include/Shader.hpp`](file:///e:/TimeEngine/Engine/Source/Runtime/RHI/Include/Shader.hpp).

### Core Principles
1. **Engine Memory & Types**:
   * Always use `CreateScope<Shader>(...)` or `CreateRef<Shader>(...)` for shader ownership. Never use raw owning pointers.
   * Shader file loading must strictly use `TEFileSystem::ReadAllText(filepath)` returning `TEString`. Never use `std::ifstream` or `std::string`.
   * Shader names and uniform identifiers must be stored as `TEString` or passed as `TEStringView`.
2. **Backend Isolation**:
   * Direct calls to backend shader APIs (e.g., `glCreateShader`, `vkCreateShaderModule`, `D3D11CreateVertexShader`) must NEVER appear outside their respective RHI source directories:
     * OpenGL: `Engine/Source/Runtime/RHI/Source/OpenGL/`
     * Vulkan: `Engine/Source/Runtime/RHI/Source/Vulkan/`
     * DirectX 11: `Engine/Source/Runtime/RHI/Source/DirectX11/`
     * Metal: `Engine/Source/Runtime/RHI/Source/Metal/`

---

## 3. Shader Authoring & Compilation Guidelines

### A. Uniform & Buffer Alignments
When declaring Uniform Buffer Objects (UBO) or Push Constants shared across backends:
* Follow `std140` / `std430` alignment rules.
* Match `TEVector4` (16 bytes), `TEMatrix4` (64 bytes), and float scalars with explicit 16-byte boundary padding.
* Engine math types from [`MathUtils.hpp`](file:///e:/TimeEngine/Engine/Source/Runtime/Math/Include/MathUtils.hpp) (`TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`) must match uniform structs directly.

### B. Validation Checklist
Before committing any shader source:
1. **Header Cleanliness**: Do not embed C++ includes in shader source assets.
2. **Deterministic Outputs**: Ensure vertex outputs match fragment shader inputs in location and type.
3. **Cross-Platform Compatibility**: Avoid vendor-specific extensions unless guarded by backend macros.

---

## 4. Verification Workflow

1. **Rule Check**:
   Run the engine rule checker to ensure no forbidden headers or raw pointers were introduced in C++ shader glue code:
   ```powershell
   .\ThirdParty\Premake\Windows\premake5.exe check-rules
   ```
2. **MSVC Build Verification**:
   Build the debug configuration to test shader compilation integration:
   ```powershell
   .\Scripts\Windows\MSVC\Build.bat Debug
   ```
