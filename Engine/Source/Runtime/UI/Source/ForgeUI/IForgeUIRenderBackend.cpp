#include "PreRequisites.h"
#include "IForgeUIRenderBackend.hpp"
#include "Log.h"
#include "RendererAPI.hpp"
#include <ForgeUI/Backend/ForgeBackend_Null.h>

class ForgeUINullBackend final : public IForgeUIRenderBackend
{
public:
    bool Initialize() override
    {
        m_Backend = CreateScope<forge::ForgeBackend_Null>();
        return m_Backend->Initialize();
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

    void SetMSDFParams(float /*pxRange*/, float /*atlasSize*/) override {}
    void SetDisplayScale(float /*scaleX*/, float /*scaleY*/) override {}

    uint64_t CreateTexture(uint32_t w, uint32_t h, const void *pixels, bool isRGBA) override
    {
        return m_Backend ? m_Backend->CreateTexture(w, h, static_cast<const uint8_t *>(pixels), isRGBA) : 0;
    }

    void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const void *pixels) override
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
    const char *GetBackendName() const override { return "ForgeUI Null"; }

private:
    TEScope<forge::ForgeBackend_Null> m_Backend;
};

TEScope<IForgeUIRenderBackend> CreateForgeUINullBackend() { return CreateScope<ForgeUINullBackend>(); }

TEScope<IForgeUIRenderBackend> IForgeUIRenderBackend::CreateForCurrentRHI()
{
    const GraphicsAPI api = RendererAPI::GetAPI();
    switch (api)
    {
#if defined(TE_TARGET_API_OPENGL) || (!defined(TE_TARGET_API_DX11) && !defined(TE_TARGET_API_VULKAN) &&                \
                                      !defined(TE_TARGET_API_OPENGLES) && !defined(TE_TARGET_API_METAL))
    case GraphicsAPI::OpenGL:
        return CreateForgeUIOpenGLBackend();
#endif
#if defined(TE_TARGET_API_OPENGLES) ||                                                                                 \
    (!defined(TE_TARGET_API_DX11) && !defined(TE_TARGET_API_VULKAN) && !defined(TE_TARGET_API_OPENGL) &&               \
     !defined(TE_TARGET_API_METAL) && !defined(TE_PLATFORM_MACOS))
    case GraphicsAPI::OpenGLES:
        return CreateForgeUIOpenGLESBackend();
#endif
#if defined(TE_PLATFORM_WINDOWS) &&                                                                                    \
    (defined(TE_TARGET_API_DX11) || (!defined(TE_TARGET_API_OPENGL) && !defined(TE_TARGET_API_VULKAN) &&               \
                                     !defined(TE_TARGET_API_OPENGLES) && !defined(TE_TARGET_API_METAL)))
    case GraphicsAPI::DirectX11:
        return CreateForgeUIDX11Backend();
#endif
#if defined(TE_PLATFORM_MACOS) &&                                                                                      \
    (defined(TE_TARGET_API_METAL) || (!defined(TE_TARGET_API_OPENGL) && !defined(TE_TARGET_API_VULKAN) &&              \
                                      !defined(TE_TARGET_API_OPENGLES) && !defined(TE_TARGET_API_DX11)))
    case GraphicsAPI::Metal:
        return CreateForgeUIMetalBackend();
#endif
#if defined(TE_TARGET_API_VULKAN) ||                                                                                   \
    (!defined(TE_TARGET_API_DX11) && !defined(TE_TARGET_API_OPENGL) && !defined(TE_TARGET_API_OPENGLES) &&             \
     !defined(TE_TARGET_API_METAL) && !defined(TE_PLATFORM_MACOS))
    case GraphicsAPI::Vulkan:
        return CreateForgeUIVulkanBackend();
#endif
    case GraphicsAPI::None:
    default:
        TE_CORE_INFO("[ForgeUI] RHI API is None/Unsupported; using Null UI backend.");
        return CreateForgeUINullBackend();
    }
}
