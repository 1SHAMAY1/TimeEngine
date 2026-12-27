# RHI & Renderer2D Architecture

TimeEngine decouples high-level rendering (`Engine/Source/Runtime/Renderer2D/`) from graphics API implementations (`Engine/Source/Runtime/RHI/`) so games and editors target one hardware abstraction across five backends.

## RHI Abstraction (`Engine/Source/Runtime/RHI/Include/`)

Core interfaces and command layers:
- **`GraphicsAPI.hpp` & `RendererAPI.hpp`** — active API selection and low-level draw/clear/viewport commands.
- **`RendererContext.hpp`** — swapchain and graphics context lifecycle.
- **`RenderCommand.hpp` & `RenderCommandQueue.hpp`** — static dispatch facade and queued command submission.
- **`BufferLayout.hpp`, `VertexBuffer.hpp`, `IndexBuffer.hpp`, `VertexArray.hpp`** — GPU geometry buffers and layouts.
- **`Shader.hpp` & `ShaderLibrary.hpp`** — shader compilation, binding, and caching.
- **`Texture.hpp`, `TextureSerializer.hpp`, `Framebuffer.hpp`** — 2D textures and offscreen render targets.
- **`TEColor.hpp` & `InstancingTypes.hpp`** — engine color helpers and instanced draw descriptors.

## Five Isolated Graphics Backends

All backend headers live in `Engine/Source/Runtime/RHI/Include/Renderer/<Backend>/` and implementations live in `Engine/Source/Runtime/RHI/Source/Backends/<Backend>/`:

| Backend | Key Implementation Characteristics | Build Flag | Runtime Flag |
| :--- | :--- | :--- | :--- |
| **OpenGL 4.5+ DSA** | Direct State Access buffers/textures via `GLAD` and `OpenGL-Registry`. | `--graphics-api=opengl` | `--api opengl` |
| **DirectX 11** | D3D11 device/context, HLSL shaders, DXGI swapchain (Windows). | `--graphics-api=dx11` | `--api dx11` |
| **Vulkan 1.3** | Dynamic loading via `volk`, explicit `VulkanContext`, command pools, SPIR-V shaders. | `--graphics-api=vulkan` | `--api vulkan` |
| **OpenGL ES 3.0** | Embedded/mobile ES profile backed by `ANGLE` on desktop platforms. | `--graphics-api=opengles` | `--api opengles` |
| **Metal** | Native Apple Metal backend (macOS). | `--graphics-api=metal` | `--api metal` |

All five backends implement non-blocking **GPU hardware timestamp queries** (`TE_GPU_PROFILE_SCOPE` inside `RenderCommand::BeginGpuProfileFrame()` / `EndGpuProfileFrame()`), feeding the GPU lane in `ProfilingLayer` and Perfetto trace exports.

### Cross-Backend Parity Captures (OpenGL vs. DirectX 11)

The asset editor captures below live directly in `Resources/Media/EditorScreenshots/OpenGL/` and `Resources/Media/EditorScreenshots/DX11/` (organized into `TScript/`, `Graph/`, and `OtherEditors/`), verifying identical layout and rendering across backends:

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/AnimationStateMachine_Graph.png" alt="OpenGL Animation State Machine Graph" />
    <p><strong>OpenGL</strong> — <code>Graph/AnimationStateMachine_Graph.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/Graph/AnimationStateMachine_Graph.png" alt="DirectX 11 Animation State Machine Graph" />
    <p><strong>DirectX 11</strong> — <code>Graph/AnimationStateMachine_Graph.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/AnimationStateMachine.png" alt="OpenGL Animation State Machine Code View" />
    <p><strong>OpenGL</strong> — <code>TScript/AnimationStateMachine.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/TScript/AnimationStateMachine.png" alt="DirectX 11 Animation State Machine Code View" />
    <p><strong>DirectX 11</strong> — <code>TScript/AnimationStateMachine.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/AudioBusAsset.png" alt="OpenGL AudioBusAsset Editor" />
    <p><strong>OpenGL</strong> — <code>OtherEditors/AudioBusAsset.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/OtherEditors/AudioBusAsset.png" alt="DirectX 11 AudioBusAsset Editor" />
    <p><strong>DirectX 11</strong> — <code>OtherEditors/AudioBusAsset.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/CurveFloat.png" alt="OpenGL CurveFloat Editor" />
    <p><strong>OpenGL</strong> — <code>OtherEditors/CurveFloat.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/OtherEditors/CurveFloat.png" alt="DirectX 11 CurveFloat Editor" />
    <p><strong>DirectX 11</strong> — <code>OtherEditors/CurveFloat.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/DataTable.png" alt="OpenGL DataTable Editor" />
    <p><strong>OpenGL</strong> — <code>OtherEditors/DataTable.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/OtherEditors/DataTable.png" alt="DirectX 11 DataTable Editor" />
    <p><strong>DirectX 11</strong> — <code>OtherEditors/DataTable.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/FlipBookAnimation.png" alt="OpenGL FlipBookAnimation Editor" />
    <p><strong>OpenGL</strong> — <code>OtherEditors/FlipBookAnimation.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/OtherEditors/FlipBookAnimation.png" alt="DirectX 11 FlipBookAnimation Editor" />
    <p><strong>DirectX 11</strong> — <code>OtherEditors/FlipBookAnimation.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/InputMappingContext.png" alt="OpenGL InputMappingContext Editor" />
    <p><strong>OpenGL</strong> — <code>OtherEditors/InputMappingContext.png</code></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/DX11/OtherEditors/InputMappingContext.png" alt="DirectX 11 InputMappingContext Editor" />
    <p><strong>DirectX 11</strong> — <code>OtherEditors/InputMappingContext.png</code></p>
  </div>
</div>

## `Renderer2D`, `RenderWorld` & Camera Subsystem (`Engine/Source/Runtime/Renderer2D/`)

```mermaid
flowchart LR
    Scene["Scene ECS Chunks\n(Sprite, Shapes, Lights, Plugins)"] --> RW["Double-Buffered RenderWorld\n& RenderExtractorRegistry"]
    RW --> Batch["Renderer2D::SubmitRenderWorld\n& RenderBatcher (Zero Scene Deps)"]
    Mat["Material / MaterialInstance\nMaterialModule / MaterialParamCollection"] --> Batch
    Batch --> PP["PostProcessStack"]
    PP --> Pool["TERenderTargetPool\n& TENestedViewportManager"]
    Pool --> RHI["RenderCommand -> Active RendererAPI Backend"]
```

Key headers:
- **Render Packets & Batching:** `RenderPackets.hpp` (`RenderPacket`, `RenderLightData`, `RenderAmbientData`, `RenderCameraData`, `RenderFrameData`), `Renderer2D.hpp`, `RenderBatcher.hpp`, `Sprite.hpp`, `SpriteSheet.hpp`, `SpriteSerializer.hpp`, `SpriteSheetSerializer.hpp`.
- **Materials & Post-Processing:** `Material.hpp`, `MaterialInstance.hpp`, `MaterialModule.hpp`, `MaterialParamCollection.hpp`, `MaterialLibrary.hpp`, `MaterialSerializer.hpp`, `MaterialTypes.hpp`, `PostProcessStack.hpp`.
- **Viewport Infrastructure:** `TEViewportContext.hpp`, `TERenderTargetPool.hpp`, `TENestedViewportManager.hpp`.
- **Cameras:** `Camera.hpp`, `OrthographicCamera.hpp`, `PerspectiveCamera.hpp`, `CameraController.hpp`.

## Math Layer (`Engine/Source/Runtime/Math/`)

`MathAPI.hpp` and `MathEngine.hpp` abstract math operations behind selectable backends (`CustomMathAPI.hpp` and `GLMMathAPI.hpp` via `MathBackendType.hpp`), ensuring GLM headers remain isolated inside `Engine/Source/Runtime/Math/`.
