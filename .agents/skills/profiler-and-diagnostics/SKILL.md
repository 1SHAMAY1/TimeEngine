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

### A. Instrumentation Scopes & Frame Telemetry
Use engine profiling macros (backed by lock-free thread-local buffers in `Runtime/Core/Include/Time/Instrumentor.hpp`) to mark performance-sensitive code regions:

```cpp
void MySubsystem::OnUpdate(Timestep ts)
{
    TE_PROFILE_FUNCTION();

    {
        TE_PROFILE_CATEGORY("Physics", "MySubsystem::PhysicsStep");
        // Update simulation
    }

    TE_PROFILE_MARKER("WaveSpawned");
    TE_PROFILE_MEMORY("MySubsystemCache", 4096);
}
```

* Name worker/dedicated threads once on startup with `TE_PROFILE_THREAD("MyWorkerThread")`.
* Frame boundaries are bracketed by `TE_PROFILE_FRAME_BEGIN()` / `TE_PROFILE_FRAME_END()` in `Application::Run()`, populating a 300-frame ring buffer for live inspection in `ProfilingLayer` and retroactive dumps.
* Hardware GPU timestamp scopes use `TE_GPU_PROFILE_SCOPE("PassName")` (inside `RenderCommand::BeginGpuProfileFrame()` / `EndGpuProfileFrame()`), supported across all 5 RHI backends: OpenGL 4.5+, DirectX 11, Vulkan 1.3, OpenGL ES 3.0, and Metal.
* `Application::Run()` intentionally keeps `TaskSystem::WaitRenderFrame()` synchronous to prevent lags/freezes during capture and dump until `RenderThread` consumes an isolated double-buffered `RenderWorld` snapshot.

### B. Modular `profile` CLI Commands (Editor Terminal Shell & TimeEngineCLI)
`ProfileCLICommand` is registered in `CLIRegistry` (`ECLITargetApp::All`) and works identically in both the Editor **Console & Terminal -> Terminal Shell** and headless `TimeEngineCLI`:

* `profile start [--name <session>] [--out <path>] [--format json|summary|csv|all]` — Start a continuous recording session.
* `profile stop` — Stop the active session, write captures to `Saved/Profiling/`, and print top CPU hotspots.
* `profile dump [--frames 120] [--format json|summary|csv|all] [--out <path>]` — Retroactively dump the last `N` frames from the ring buffer (even if `profile start` wasn't called).
* `profile status [--json]` — Show active session, buffered frames, latest FPS/ms, draw calls, and heap MB.
* `profile mark <label>` — Record an instant timeline marker visible in both the Editor Frame Scrubber and Perfetto traces.
* `profile clear` — Reset ring buffer and telemetry history.

Output `.json` files use Chrome Trace Event Format with named thread lanes and counter tracks, and open directly in `https://ui.perfetto.dev` or `chrome://tracing`.

### C. Logging Guidelines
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
2. **Compile with Debug / Release Configurations** (build scripts maintain per-config CMake cache stamps automatically):
   ```powershell
   .\Scripts\Windows\MSVC\Build.bat Debug
   ```
3. **Execute Test Suite** (`RunTests.bat` and `RunStressTests.bat` auto-select the newest `TimeEditor.exe` by timestamp, preferring Debug over Release):
   ```powershell
   .\Scripts\Windows\RunTests.bat
   ```
