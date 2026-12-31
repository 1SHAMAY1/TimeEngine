#include "PreRequisites.h"
#include "IForgeUIRenderBackend.hpp"
#include "Log.h"
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"

#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
#include <ForgeUI/Backend/ForgeBackend_DX11.h>

class ForgeUIDX11Backend final : public IForgeUIRenderBackend
{
public:
    bool Initialize() override
    {
        auto &dx11 = DX11Context::Get();
        if (!dx11.Device || !dx11.DeviceContext)
        {
            TE_CORE_ERROR("[ForgeUI DX11] DX11Context Device/DeviceContext is null.");
            return false;
        }

        m_Backend = CreateScope<forge::ForgeBackend_DX11>();
        m_Backend->SetDevice(dx11.Device, dx11.DeviceContext);
        m_Backend->SetAutoClear(false);
        if (!m_Backend->Initialize())
        {
            TE_CORE_ERROR("[ForgeUI DX11] Failed to initialize ForgeBackend_DX11.");
            m_Backend.reset();
            return false;
        }
        TE_CORE_INFO("[ForgeUI DX11] Native DirectX 11 backend initialized.");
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
            m_Backend->BeginFrame(w, h);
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
    const char *GetBackendName() const override { return "ForgeUI DirectX 11"; }

private:
    TEScope<forge::ForgeBackend_DX11> m_Backend;
};

TEScope<IForgeUIRenderBackend> CreateForgeUIDX11Backend() { return CreateScope<ForgeUIDX11Backend>(); }
#else
TEScope<IForgeUIRenderBackend> CreateForgeUIDX11Backend()
{
    TE_CORE_WARN("[ForgeUI DX11] DirectX 11 backend not compiled in this build; using Null backend.");
    return CreateForgeUINullBackend();
}
#endif
