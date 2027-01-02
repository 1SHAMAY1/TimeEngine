#pragma once
#include "PreRequisites.h"
#include <ForgeUI/Render/IForgeBackend.h>

/// Internal RHI-backed ForgeUI render backend adapter.
/// Auto-selected from TimeEngine's RendererAPI::GetAPI().
class IForgeUIRenderBackend
{
public:
    virtual ~IForgeUIRenderBackend() = default;

    virtual bool Initialize() = 0;
    virtual void Shutdown() = 0;

    virtual void BeginFrame(uint32_t displayWidth, uint32_t displayHeight) = 0;
    virtual void RenderDrawList(const forge::ForgeDrawList *drawList) = 0;
    virtual void EndFrame() = 0;

    virtual void SetMSDFParams(float pxRange, float atlasSize) = 0;
    virtual void SetDisplayScale(float scaleX, float scaleY) = 0;

    virtual uint64_t CreateTexture(uint32_t width, uint32_t height, const void *pixels, bool isRGBA = true) = 0;
    virtual void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                               const void *pixels) = 0;
    virtual void DestroyTexture(uint64_t handle) = 0;

    virtual void SyncSceneBuffer(const forge::ForgeGpuPrimitive *data, uint32_t count,
                                 const forge::ForgeDirtyRange *dirtyRanges, uint32_t rangeCount) = 0;
    virtual void RenderSceneBuffer(uint32_t count) = 0;
    virtual void SetGpuTime(float timeSeconds) = 0;
    virtual void SyncGpuAnimSlots(const void *slots, uint32_t slotCount) = 0;

    virtual forge::IForgeBackend *GetNativeBackend() = 0;
    virtual const char *GetBackendName() const = 0;

    /// Auto-selects and creates the native ForgeUI GPU backend matching RendererAPI::GetAPI().
    static TEScope<IForgeUIRenderBackend> CreateForCurrentRHI();
};

TEScope<IForgeUIRenderBackend> CreateForgeUIOpenGLBackend();
TEScope<IForgeUIRenderBackend> CreateForgeUIOpenGLESBackend();
TEScope<IForgeUIRenderBackend> CreateForgeUIDX11Backend();
TEScope<IForgeUIRenderBackend> CreateForgeUIMetalBackend();
TEScope<IForgeUIRenderBackend> CreateForgeUIVulkanBackend();
TEScope<IForgeUIRenderBackend> CreateForgeUINullBackend();
