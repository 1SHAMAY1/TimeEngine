#pragma once
#include "PreRequisites.h"
#include "Framebuffer.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"

struct TERenderTargetDescriptor
{
    uint32_t Width = 0;
    uint32_t Height = 0;
    FramebufferTextureFormat ColorFormat = FramebufferTextureFormat::RGBA8;
    bool HasDepth = true;

    bool operator==(const TERenderTargetDescriptor &other) const
    {
        return Width == other.Width && Height == other.Height && ColorFormat == other.ColorFormat &&
               HasDepth == other.HasDepth;
    }
};

class TE_API TERenderTargetPool
{
public:
    static TERenderTargetPool &Get()
    {
        static TERenderTargetPool s_Instance;
        return s_Instance;
    }

    TERef<Framebuffer> AcquireTransientTarget(uint32_t width, uint32_t height,
                                              FramebufferTextureFormat format = FramebufferTextureFormat::RGBA8,
                                              bool hasDepth = true)
    {
        uint32_t qWidth = ((width + 31) / 32) * 32;
        uint32_t qHeight = ((height + 31) / 32) * 32;

        for (size_t i = 0; i < m_AvailablePool.Size(); ++i)
        {
            auto &entry = m_AvailablePool[i];
            if (entry.Spec.Width == qWidth && entry.Spec.Height == qHeight && entry.Spec.ColorFormat == format &&
                entry.Spec.HasDepth == hasDepth)
            {
                TERef<Framebuffer> target = entry.Buffer;
                m_AvailablePool.RemoveAt(i);
                m_InUsePool.Add({{qWidth, qHeight, format, hasDepth}, target, m_CurrentFrameIndex});
                return target;
            }
        }

        FramebufferSpecification spec;
        spec.Width = qWidth;
        spec.Height = qHeight;
        spec.Attachments = hasDepth ? FramebufferAttachmentSpecification({format, FramebufferTextureFormat::Depth})
                                    : FramebufferAttachmentSpecification({format});

        TERef<Framebuffer> newBuffer = Framebuffer::Create(spec);
        m_InUsePool.Add({{qWidth, qHeight, format, hasDepth}, newBuffer, m_CurrentFrameIndex});
        return newBuffer;
    }

    void ReleaseTransientTarget(TERef<Framebuffer> buffer)
    {
        for (size_t i = 0; i < m_InUsePool.Size(); ++i)
        {
            if (m_InUsePool[i].Buffer == buffer)
            {
                m_AvailablePool.Add(m_InUsePool[i]);
                m_InUsePool.RemoveAt(i);
                return;
            }
        }
    }

    void TickFrame() { m_CurrentFrameIndex++; }

    void Clear()
    {
        m_AvailablePool.Clear();
        m_InUsePool.Clear();
        m_CurrentFrameIndex = 0;
    }

private:
    struct PooledEntry
    {
        TERenderTargetDescriptor Spec;
        TERef<Framebuffer> Buffer;
        uint64_t LastUsedFrame = 0;
    };

    TEArray<PooledEntry> m_AvailablePool;
    TEArray<PooledEntry> m_InUsePool;
    uint64_t m_CurrentFrameIndex = 0;
};
