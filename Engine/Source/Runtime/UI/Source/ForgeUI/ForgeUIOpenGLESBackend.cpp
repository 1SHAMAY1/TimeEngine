#include "PreRequisites.h"
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#endif
#include "IForgeUIRenderBackend.hpp"
#include "Log.h"
#include <ForgeUI/Backend/ForgeBackend_OpenGL.h>
#include <GLFW/glfw3.h>

static void *ForgeGLESProcLoader(const char *name)
{
#if defined(_WIN32)
    static HMODULE s_GLESv2 = nullptr;
    if (!s_GLESv2)
    {
        s_GLESv2 = GetModuleHandleA("libGLESv2.dll");
        if (!s_GLESv2)
            s_GLESv2 = LoadLibraryA("libGLESv2.dll");
    }
    if (s_GLESv2)
    {
        if (void *sym = reinterpret_cast<void *>(GetProcAddress(s_GLESv2, name)))
            return sym;
    }
#endif
    return reinterpret_cast<void *>(glfwGetProcAddress(name));
}

class ForgeUIOpenGLESBackend final : public IForgeUIRenderBackend
{
public:
    bool Initialize() override
    {
        m_Backend = CreateScope<forge::ForgeBackend_OpenGL>();
        m_Backend->SetShaderProfile(forge::ForgeShaderProfile::GLSL_ES_300);
        m_Backend->SetCustomLoader(&ForgeGLESProcLoader);
        m_Backend->SetAutoClear(false);
        if (!m_Backend->Initialize())
        {
            TE_CORE_ERROR("[ForgeUI OpenGLES] Failed to initialize ForgeBackend_OpenGL (GLSL_ES_300).");
            m_Backend.reset();
            return false;
        }
        TE_CORE_INFO("[ForgeUI OpenGLES] Native OpenGL ES 3.0 backend initialized.");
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
    const char *GetBackendName() const override { return "ForgeUI OpenGL ES"; }

private:
    TEScope<forge::ForgeBackend_OpenGL> m_Backend;
};

TEScope<IForgeUIRenderBackend> CreateForgeUIOpenGLESBackend() { return CreateScope<ForgeUIOpenGLESBackend>(); }
