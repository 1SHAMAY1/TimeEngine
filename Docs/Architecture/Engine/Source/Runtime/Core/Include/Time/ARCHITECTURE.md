# Core Profiler (`Instrumentor`) & Modular CLI Architecture

The Core Profiler subsystem lives in `Engine/Source/Runtime/Core/Include/Time/Instrumentor.hpp` and `Engine/Source/Runtime/Core/Source/Time/Instrumentor.cpp`. It provides low-overhead, multi-threaded CPU/frame instrumentation, a 300-frame in-memory ring buffer, continuous capture sessions, and Perfetto/Chrome Trace JSON + Summary TXT + CSV exporters.

---

## Architecture & Data Flow

```mermaid
flowchart LR
    Macros["TE_PROFILE_SCOPE / CATEGORY / MARKER / MEMORY"] --> TLS["thread_local ThreadLocalProfileBuffer"]
    TLS -->|"EndFrame() drain"| Ring["300-Frame Ring Buffer (ProfileFrameSnapshot)"]
    Ring --> UI["Editor ProfilingLayer (Flame Graph / Call Tree / Scrubber)"]
    Ring -->|"profile dump / stop"| Exporters["Saved/Profiling/*.json, *.txt, *.csv"]
    CLI["CLIRegistry: ProfileCLICommand"] --> Ring
```

---

## Key Capabilities

1. **Zero-Contention Thread-Local Scope Recording**:
   - Each thread owns a `thread_local ThreadLocalProfileBuffer` with its own depth stack and real OS thread ID (`GetCurrentThreadId()` / `pthread_self()`).
   - Threads register human-readable names via `TE_PROFILE_THREAD("MainThread")`, `"WidgetThread"`, `"RenderThread"`, etc., emitted as Chrome Trace `thread_name` metadata events.
2. **Unified Runtime Data Source (Zero Upward Dependencies)**:
   - `Application`, `Scene`, `PhysicsWorld`, and `RenderBatcher` record scopes and counters directly into `Instrumentor::Get()` without depending on `Framework/Application`'s `ProfilingLayer`.
   - Profiling works identically in `TimeEditor`, standalone `RuntimeLayer`, and headless tests/CLI.
3. **Modular `profile` Command (`CLIRegistry`)**:
   - Implemented in `Engine/Source/Runtime/Core/Include/CLI/ProfileCLICommand.hpp` and registered with `ECLITargetApp::All`.
   - Dispatched automatically in both `TimeEngineCLI` and the Editor `TerminalPanel` (via `CLIRegistry::DispatchLine`):
     - `profile start [--name <session>] [--out <path>] [--format json|summary|csv|all]`
     - `profile stop`
     - `profile dump [--frames 120] [--format json|summary|csv|all] [--out <path>]`
     - `profile status [--json]`
     - `profile mark <label>`
     - `profile clear`
4. **Export Formats (`Saved/Profiling/`)**:
   - **`.json`**: Chrome Trace / Perfetto format (`ui.perfetto.dev` / `chrome://tracing`) with named thread lanes, `ph:"X"` scopes, `ph:"i"` markers, `ph:"C"` counter tracks, and `networkSummary`.
   - **`.txt`**: Human/AI-readable summary with Avg/Min/Max/P95/P99/1% Low FPS & Frame Time and Top 20 CPU hotspots.
   - **`.csv`**: Per-frame tabular metrics for spreadsheet or automated regression analysis.
