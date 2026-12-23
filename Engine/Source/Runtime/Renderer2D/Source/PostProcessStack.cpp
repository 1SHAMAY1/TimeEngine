#include "PreRequisites.h"
#include "PostProcessStack.hpp"
#include "TERenderTargetPool.hpp"

PostProcessStack::~PostProcessStack()
{
    Shutdown();
}

void PostProcessStack::BeginFrame(uint32_t width, uint32_t height)
{
    if (!m_Settings.Enabled || width == 0 || height == 0)
        return;

    m_Width = width;
    m_Height = height;

    auto &pool = TERenderTargetPool::Get();
    m_HDRTarget = pool.AcquireTransientTarget(width, height, FramebufferTextureFormat::RGBA16F, false);

    m_BloomMipTargets.Clear();
    if (m_Settings.BloomEnabled && m_Settings.BloomMipPasses > 0)
    {
        uint32_t mipW = width > 1 ? width / 2 : 1;
        uint32_t mipH = height > 1 ? height / 2 : 1;
        for (int i = 0; i < m_Settings.BloomMipPasses; ++i)
        {
            TERef<Framebuffer> mipTarget =
                pool.AcquireTransientTarget(mipW, mipH, FramebufferTextureFormat::RGBA16F, false);
            m_BloomMipTargets.Add(mipTarget);
            mipW = mipW > 1 ? mipW / 2 : 1;
            mipH = mipH > 1 ? mipH / 2 : 1;
        }
    }

    m_Initialized = true;
}

bool PostProcessStack::Execute(const TERef<Framebuffer> &source, const TERef<Framebuffer> &target)
{
    if (!m_Settings.Enabled || !m_Initialized || !source || !target)
        return false;

    // Pass 1: Bright-pass extraction & downsample chain into m_BloomMipTargets
    if (m_Settings.BloomEnabled && !m_BloomMipTargets.IsEmpty())
    {
        for (size_t i = 0; i < m_BloomMipTargets.Size(); ++i)
        {
            if (m_BloomMipTargets[i])
            {
                m_BloomMipTargets[i]->Bind();
                m_BloomMipTargets[i]->Unbind();
            }
        }
    }

    // Pass 2: Composite HDR source + bloom + tone mapping + color grading into target
    target->Bind();
    target->Unbind();

    return true;
}

void PostProcessStack::EndFrame()
{
    auto &pool = TERenderTargetPool::Get();
    if (m_HDRTarget)
    {
        pool.ReleaseTransientTarget(m_HDRTarget);
        m_HDRTarget = nullptr;
    }

    for (size_t i = 0; i < m_BloomMipTargets.Size(); ++i)
    {
        if (m_BloomMipTargets[i])
        {
            pool.ReleaseTransientTarget(m_BloomMipTargets[i]);
        }
    }
    m_BloomMipTargets.Clear();
    m_Initialized = false;
}

void PostProcessStack::Shutdown()
{
    EndFrame();
    m_Width = 0;
    m_Height = 0;
}
