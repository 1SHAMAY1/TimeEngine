#include "Renderer/Metal/MetalFramebuffer.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "Log.h"

#ifdef TE_SUPPORT_METAL
#import <Metal/Metal.h>

static void ReleaseMetalFramebufferTexDeferred(uint64_t handle, uint64_t /*aux*/)
{
    if (handle != 0u)
    {
        id<MTLTexture> tex = (__bridge_transfer id<MTLTexture>)reinterpret_cast<void *>(static_cast<uintptr_t>(handle));
        tex = nil;
    }
}
#endif

MetalFramebuffer::MetalFramebuffer(const FramebufferSpecification &spec)
    : m_Specification(spec)
{
    Invalidate();
}

MetalFramebuffer::~MetalFramebuffer()
{
#ifdef TE_SUPPORT_METAL
    if (m_ColorTexture)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalFramebufferTexDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_ColorTexture)));
        m_ColorTexture = nullptr;
    }
    if (m_DepthTexture)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalFramebufferTexDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_DepthTexture)));
        m_DepthTexture = nullptr;
    }
#endif
}

void MetalFramebuffer::Invalidate()
{
#ifdef TE_SUPPORT_METAL
    if (m_ColorTexture)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalFramebufferTexDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_ColorTexture)));
        m_ColorTexture = nullptr;
    }
    if (m_DepthTexture)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalFramebufferTexDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_DepthTexture)));
        m_DepthTexture = nullptr;
    }

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device || m_Specification.Width == 0 || m_Specification.Height == 0)
        return;

    MTLTextureDescriptor *colorDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                          width:m_Specification.Width
                                                                                         height:m_Specification.Height
                                                                                      mipmapped:NO];
    colorDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    id<MTLTexture> colorTex = [device newTextureWithDescriptor:colorDesc];
    m_ColorTexture = (__bridge_retained void *)colorTex;
#endif
}

void MetalFramebuffer::Bind()
{
}

void MetalFramebuffer::Unbind()
{
}

void MetalFramebuffer::Resize(uint32_t width, uint32_t height)
{
    m_Specification.Width = width;
    m_Specification.Height = height;
    Invalidate();
}

bool MetalFramebuffer::ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA)
{
#ifdef TE_SUPPORT_METAL
    if (attachmentIndex != 0 || !m_ColorTexture)
        return false;
    if (m_Specification.Width == 0 || m_Specification.Height == 0)
        return false;

    id<MTLTexture> colorTex = (__bridge id<MTLTexture>)m_ColorTexture;
    const NSUInteger width = m_Specification.Width;
    const NSUInteger height = m_Specification.Height;
    const NSUInteger bytesPerRow = width * 4;
    outRGBA.Resize(static_cast<size_t>(bytesPerRow * height));

    MTLRegion region = MTLRegionMake2D(0, 0, width, height);
    [colorTex getBytes:outRGBA.Data() bytesPerRow:bytesPerRow fromRegion:region mipmapLevel:0];
    return true;
#else
    (void)attachmentIndex;
    (void)outRGBA;
    return false;
#endif
}
