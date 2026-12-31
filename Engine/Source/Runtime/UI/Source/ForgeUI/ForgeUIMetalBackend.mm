#include "PreRequisites.h"
#include "IForgeUIRenderBackend.hpp"
#include "Log.h"

#if defined(__APPLE__) && defined(FORGE_HAS_METAL) && FORGE_HAS_METAL
#include <ForgeUI/Backend/ForgeBackend_Metal.h>
#include "Renderer/Metal/MetalRendererAPI.hpp"

class ForgeUIMetalBackend final : public IForgeUIRenderBackend
{
public:
    bool Initialize() override
    {
        m_Backend = CreateScope<forge::ForgeBackend_Metal>();
        m_Backend->SetDevice(MetalRendererAPI::GetDevice());
        m_Backend->SetColorPixelFormat(80); // MTLPixelFormatBGRA8Unorm
        if (!m_Backend->Initialize())
        {
            TE_CORE_ERROR("[ForgeUI Metal] Failed to initialize ForgeBackend_Metal.");
            m_Backend.reset();
            return false;
        }
        TE_CORE_INFO("[ForgeUI Metal] Native Metal backend initialized.");
        return true;
    }

    void Shutdown() override
    {
        if (m_Backend)
        {
            m_Backend->Shutdown();
            m_Backend.reset();
        }
    }

    void BeginFrame(uint32_t w, uint32_t h) override
    {
        if (m_Backend)
        {
            m_Backend->SetRenderEncoder(MetalRendererAPI::GetCurrentRenderEncoder());
            m_Backend->BeginFrame(w, h);
        }
    }

    void RenderDrawList(const forge::ForgeDrawList *drawList) override
    {
        if (m_Backend)
            m_Backend->RenderDrawList(drawList);
    }

    void EndFrame() override
    {
        if (m_Backend)
            m_Backend->EndFrame();
    }

    void SetMSDFParams(float pxRange, float atlasSize) override
    {
        if (m_Backend)
            m_Backend->SetMSDFParams(pxRange, atlasSize);
    }

    void SetDisplayScale(float scaleX, float scaleY) override
    {
        if (m_Backend)
            m_Backend->SetDisplayScale(scaleX, scaleY);
    }

    uint64_t CreateTexture(uint32_t w, uint32_t h, const void *pixels, bool isRGBA) override
    {
        return m_Backend ? m_Backend->CreateTexture(w, h, static_cast<const uint8_t *>(pixels), isRGBA) : 0;
    }

    void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                       const void *pixels) override
    {
        if (m_Backend)
            m_Backend->UpdateTexture(handle, x, y, w, h, static_cast<const uint8_t *>(pixels));
    }

    void DestroyTexture(uint64_t handle) override
    {
        if (m_Backend)
            m_Backend->DestroyTexture(handle);
    }

    void SyncSceneBuffer(const forge::ForgeGpuPrimitive *data, uint32_t count,
                         const forge::ForgeDirtyRange *dirtyRanges, uint32_t rangeCount) override
    {
        if (m_Backend)
            m_Backend->SyncSceneBuffer(data, count, dirtyRanges, rangeCount);
    }

    void RenderSceneBuffer(uint32_t count) override
    {
        if (m_Backend)
            m_Backend->RenderSceneBuffer(count);
    }

    void SetGpuTime(float timeSeconds) override
    {
        if (m_Backend)
            m_Backend->SetGpuTime(timeSeconds);
    }

    void SyncGpuAnimSlots(const void *slots, uint32_t slotCount) override
    {
        if (m_Backend)
            m_Backend->SyncGpuAnimSlots(slots, slotCount);
    }

    forge::IForgeBackend *GetNativeBackend() override { return m_Backend.get(); }
    const char *GetBackendName() const override { return "ForgeUI Metal"; }

private:
    TEScope<forge::ForgeBackend_Metal> m_Backend;
};

TEScope<IForgeUIRenderBackend> CreateForgeUIMetalBackend() { return CreateScope<ForgeUIMetalBackend>(); }
#else
TEScope<IForgeUIRenderBackend> CreateForgeUIMetalBackend()
{
    TE_CORE_WARN("[ForgeUI Metal] Metal backend not compiled in this build; using Null backend.");
    return CreateForgeUINullBackend();
}
#endif
