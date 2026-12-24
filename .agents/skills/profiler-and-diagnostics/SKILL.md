---
name: profiler-and-diagnostics
description: >-
  Use this skill when investigating performance bottlenecks, GPU/CPU frame budgets, memory allocation spikes, RenderDoc frame captures, or Tracy profiler zones in TimeEngine.
---

# Profiler and Diagnostics Skill

This skill provides step-by-step procedures for diagnosing performance bottlenecks, profiling CPU/GPU frame times, tracking allocations, and capturing frames in TimeEngine.

---

## 1. When to Use

Activate this skill when:
* Profiling tick functions, render passes, or physics steps for frame spikes.
* Instrumenting code with CPU profiling zones (`TE_PROFILE_SCOPE`, `TE_PROFILE_FUNCTION`).
* Auditing memory allocations to identify memory leaks or unbounded container growth.
* Setting up or triggering RenderDoc captures for draw call analysis.
* Running headless stress tests to verify engine stability under load.

---

## 2. Profiling & Diagnostics Architecture

### A. Instrumentation Scopes
Use engine profiling macros to mark performance-sensitive code regions:

```cpp
void MySubsystem::OnUpdate(Timestep ts)
{
    TE_PROFILE_FUNCTION();

    {
        TE_PROFILE_SCOPE("MySubsystem::PhysicsStep");
        // Update simulation
    }
}
```

### B. Logging Guidelines
* Engine internals: Use `TE_CORE_INFO`, `TE_CORE_WARN`, `TE_CORE_ERROR`.
* Game / Sandbox code: Use `TE_CLIENT_INFO`, `TE_CLIENT_WARN`, `TE_CLIENT_ERROR`.
* Format strings using `TEString` or engine string formatters. Never use `std::cout`, `std::cerr`, or `<iostream>`.

---

## 3. Diagnostic Procedures

### 1. Memory Safety & Leak Detection
* Confirm all dynamic allocations are managed via `CreateScope<T>(...)` or `CreateRef<T>(...)`.
* Inspect container capacities: Ensure large `TEArray` instances reserve capacity where element counts are known ahead of time.
* Verify zero raw `new` / `delete` calls across the codebase using the rule checker:
  ```powershell
  .\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
  ```

### 2. Running Headless Tests & Stress Tests
TimeEngine provides automated test runners in `Scripts/Windows/`:

* **Unit & Integration Tests**:
  ```powershell
  .\Scripts\Windows\RunTests.bat
  ```
* **Stress Tests** (continuous allocations, entity spawn/destroy loops, frame rate stability):
  ```powershell
  .\Scripts\Windows\RunStressTests.bat
  ```

### 3. GPU Frame Capture (RenderDoc)
* Launch TimeEditor or Sandbox under RenderDoc.
* Trigger a frame capture via RenderDoc overlay (F11 / PrintScreen) or via programmatic engine capture triggers in the active RHI backend.
* Inspect pipeline state, vertex buffer bindings, shader stages, and rasterizer state to verify state machine correctness.

---

## 4. Verification Workflow

1. **Verify No Profiling Code Leaks Forbidden Headers**:
   ```powershell
   .\ThirdParty\Premake\Windows\premake5.exe check-rules
   ```
2. **Compile with Debug / Release Configurations**:
   ```powershell
   .\Scripts\Windows\MSVC\BuildDebug.bat
   ```
3. **Execute Test Suite**:
   ```powershell
   .\Scripts\Windows\RunTests.bat
   ```
