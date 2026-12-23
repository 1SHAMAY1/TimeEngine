#include "Pipeline/Lighting2DPipeline.hpp"
#include "TERenderTargetPool.hpp"

Lighting2DPipeline::~Lighting2DPipeline()
{
    EndFrame();
}

void Lighting2DPipeline::BeginFrame(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0)
        return;

    m_Width = width;
    m_Height = height;

    auto &pool = TERenderTargetPool::Get();
    m_OccluderTarget = pool.AcquireTransientTarget(width, height, FramebufferTextureFormat::RGBA8, false);
    m_EmissiveTarget = pool.AcquireTransientTarget(width, height, FramebufferTextureFormat::RGBA16F, false);
    m_SDFPingTarget = pool.AcquireTransientTarget(width, height, FramebufferTextureFormat::RGBA16F, false);
    m_SDFPongTarget = pool.AcquireTransientTarget(width, height, FramebufferTextureFormat::RGBA16F, false);
    m_LightingTarget = pool.AcquireTransientTarget(width, height, FramebufferTextureFormat::RGBA16F, false);
}

void Lighting2DPipeline::Execute(const TEArray<Light2DData> &lights, const TEArray<ShadowCaster2DData> &casters)
{
    m_Stats.LightCount = static_cast<uint32_t>(lights.Size());
    m_Stats.CasterCount = static_cast<uint32_t>(casters.Size());
    m_Stats.Technique = m_Technique;
    m_Stats.JumpFloodSteps = 0;

    if (!m_OccluderTarget || !m_LightingTarget)
        return;

    ExecuteGBufferPass(casters);

    if (m_Technique == ELightingTechnique::SDFRayTracing || m_Technique == ELightingTechnique::Radiosity2D)
    {
        ExecuteJumpFloodSDFPass();
    }

    ExecuteLightingResolvePass(lights);
}

void Lighting2DPipeline::ExecuteGBufferPass(const TEArray<ShadowCaster2DData> &casters)
{
    (void)casters;
    if (m_OccluderTarget)
    {
        m_OccluderTarget->Bind();
        m_OccluderTarget->Unbind();
    }

    if (m_EmissiveTarget)
    {
        m_EmissiveTarget->Bind();
#if defined(TE_HAS_PLUGIN_PARTICLEFXPLUGIN)
        // Optional hook: render emissive particles into m_EmissiveTarget
#endif
        m_EmissiveTarget->Unbind();
    }
}

void Lighting2DPipeline::ExecuteJumpFloodSDFPass()
{
    uint32_t maxDim = m_Width > m_Height ? m_Width : m_Height;
    uint32_t step = maxDim >> 1;
    uint32_t stepCount = 0;

    while (step >= 1)
    {
        TERef<Framebuffer> dst = (stepCount % 2 == 0) ? m_SDFPongTarget : m_SDFPingTarget;
        if (dst)
        {
            dst->Bind();
            dst->Unbind();
        }
        step >>= 1;
        stepCount++;
    }

    m_Stats.JumpFloodSteps = stepCount;
}

void Lighting2DPipeline::ExecuteLightingResolvePass(const TEArray<Light2DData> &lights)
{
    (void)lights;
    if (m_LightingTarget)
    {
        m_LightingTarget->Bind();
#if defined(TE_HAS_PLUGIN_MATERIALSYSTEMPLUGIN)
        // Optional hook: composite emissive/normal contributions from MaterialSystemPlugin
#endif
        m_LightingTarget->Unbind();
    }
}

void Lighting2DPipeline::EndFrame()
{
    auto &pool = TERenderTargetPool::Get();
    auto release = [&pool](TERef<Framebuffer> &fb)
    {
        if (fb)
        {
            pool.ReleaseTransientTarget(fb);
            fb = nullptr;
        }
    };

    release(m_OccluderTarget);
    release(m_EmissiveTarget);
    release(m_SDFPingTarget);
    release(m_SDFPongTarget);
    release(m_LightingTarget);
}
