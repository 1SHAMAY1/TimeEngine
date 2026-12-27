#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "Framebuffer.hpp"

enum class EViewportTickPolicy : uint8_t
{
    FullTick,   // Ticks physics, scripts, and animations at engine tick rate (60 Hz)
    RenderOnly, // Shares parent scene simulation, only renders distinct camera/HUD
    Throttled,  // Ticks/renders at reduced custom FPS (e.g. 15 Hz for security cams / minimaps)
    OnDemand    // Only renders when explicitly marked dirty or visible on screen
};

enum class EViewportRenderPassFlags : uint32_t
{
    None = 0,
    DrawSprites = 1 << 0,
    DrawTilemaps = 1 << 1,
    DrawLighting2D = 1 << 2,
    DrawParticles = 1 << 3,
    DrawDebugPhysics = 1 << 4,
    DrawUI = 1 << 5,
    ApplyPostProcess = 1 << 6,
    DefaultAll = 0xFFFFFFFF
};

struct TE_API ViewportPostProcessSettings
{
    bool EnableBloom = true;
    bool EnableCRTFilter = false;
    bool EnableColorGrading = false;
    float Exposure = 1.0f;
    TEVector4 VignetteColor{0.0f, 0.0f, 0.0f, 0.0f};
};

class TE_API TEViewportContext
{
public:
    TEViewportContext(const TEString &name, uint32_t width, uint32_t height)
        : m_Name(name), m_Width(width), m_Height(height)
    {
        FramebufferSpecification spec;
        spec.Width = width > 0 ? width : 1280;
        spec.Height = height > 0 ? height : 720;
        spec.Attachments = {FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth};
        m_Framebuffer = Framebuffer::Create(spec);
    }

    void ReleaseRetiredFramebuffer() { m_RetiredFramebuffer.Reset(); }

    void Resize(uint32_t width, uint32_t height)
    {
        if (width == 0 || height == 0 || (m_Width == width && m_Height == height))
            return;
        m_Width = width;
        m_Height = height;
        if (m_Framebuffer)
        {
            // Keep the previous framebuffer (and its DX11 SRV / Vulkan descriptor) alive
            // until the next frame so in-flight UI draw lists never sample a destroyed texture.
            m_RetiredFramebuffer = m_Framebuffer;
            FramebufferSpecification spec;
            spec.Width = width;
            spec.Height = height;
            spec.Attachments = {FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth};
            m_Framebuffer = Framebuffer::Create(spec);
        }
    }

    TERef<Framebuffer> GetFramebuffer() const { return m_Framebuffer; }
    uint32_t GetWidth() const { return m_Width; }
    uint32_t GetHeight() const { return m_Height; }
    const TEString &GetName() const { return m_Name; }

    void SetTickPolicy(EViewportTickPolicy policy) { m_TickPolicy = policy; }
    EViewportTickPolicy GetTickPolicy() const { return m_TickPolicy; }

    void SetRenderPassFlags(uint32_t flags) { m_RenderPassFlags = flags; }
    uint32_t GetRenderPassFlags() const { return m_RenderPassFlags; }

    void SetThrottledInterval(float intervalSeconds) { m_ThrottledInterval = intervalSeconds; }
    float GetThrottledInterval() const { return m_ThrottledInterval; }

    bool ShouldRenderThisFrame(float deltaTime)
    {
        if (m_TickPolicy == EViewportTickPolicy::OnDemand)
            return m_IsDirty;
        if (m_TickPolicy == EViewportTickPolicy::Throttled)
        {
            m_AccumulatedTime += deltaTime;
            if (m_AccumulatedTime >= m_ThrottledInterval)
            {
                m_AccumulatedTime = 0.0f;
                return true;
            }
            return false;
        }
        return true;
    }

    void MarkDirty() { m_IsDirty = true; }
    void ClearDirty() { m_IsDirty = false; }

    ViewportPostProcessSettings &GetPostProcessSettings() { return m_PostProcess; }
    const ViewportPostProcessSettings &GetPostProcessSettings() const { return m_PostProcess; }

private:
    TEString m_Name;
    uint32_t m_Width = 1280;
    uint32_t m_Height = 720;
    TERef<Framebuffer> m_Framebuffer;
    TERef<Framebuffer> m_RetiredFramebuffer;

    EViewportTickPolicy m_TickPolicy = EViewportTickPolicy::FullTick;
    uint32_t m_RenderPassFlags = (uint32_t)EViewportRenderPassFlags::DefaultAll;
    ViewportPostProcessSettings m_PostProcess;

    float m_ThrottledInterval = 0.066f;
    float m_AccumulatedTime = 0.0f;
    bool m_IsDirty = true;
};
