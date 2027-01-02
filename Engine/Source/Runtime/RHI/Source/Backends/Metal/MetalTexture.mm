#include "Renderer/Metal/MetalTexture.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "Log.h"

#ifdef TE_SUPPORT_METAL
#import <Metal/Metal.h>

static void ReleaseMetalTextureObjDeferred(uint64_t handle, uint64_t /*aux*/)
{
    if (handle != 0u)
    {
        id<MTLTexture> tex = (__bridge_transfer id<MTLTexture>)reinterpret_cast<void *>(static_cast<uintptr_t>(handle));
        tex = nil;
    }
}

static void ReleaseMetalSamplerObjDeferred(uint64_t handle, uint64_t /*aux*/)
{
    if (handle != 0u)
    {
        id<MTLSamplerState> sampler =
            (__bridge_transfer id<MTLSamplerState>)reinterpret_cast<void *>(static_cast<uintptr_t>(handle));
        sampler = nil;
    }
}
#endif

extern "C" {

void *MetalCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data, bool generateMipmaps)
{
#ifdef TE_SUPPORT_METAL
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device || width == 0 || height == 0 || !data)
        return nullptr;

    MTLPixelFormat pixelFormat = MTLPixelFormatRGBA8Unorm;
    if (channels == 1)
        pixelFormat = MTLPixelFormatR8Unorm;
    else if (channels == 2)
        pixelFormat = MTLPixelFormatRG8Unorm;
    else if (channels == 4)
        pixelFormat = MTLPixelFormatRGBA8Unorm;

    MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:pixelFormat
                                                                                    width:width
                                                                                   height:height
                                                                                mipmapped:generateMipmaps ? YES : NO];
    desc.usage = MTLTextureUsageShaderRead;

    id<MTLTexture> texture = [device newTextureWithDescriptor:desc];
    if (!texture)
    {
        TE_CORE_ERROR("Metal: Failed to create texture with dimensions ({0}, {1})", width, height);
        return nullptr;
    }

    NSUInteger bytesPerRow = width * channels;
    MTLRegion region = MTLRegionMake2D(0, 0, width, height);
    [texture replaceRegion:region mipmapLevel:0 withBytes:data bytesPerRow:bytesPerRow];

    return (__bridge_retained void *)texture;
#else
    return nullptr;
#endif
}

void MetalDestroyTexture(void *texture)
{
#ifdef TE_SUPPORT_METAL
    if (texture)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalTextureObjDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(texture)));
    }
#endif
}

void MetalDestroySampler(void *sampler)
{
#ifdef TE_SUPPORT_METAL
    if (sampler)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalSamplerObjDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(sampler)));
    }
#endif
}

void MetalUpdateTextureParameters(void *texture, void **ioSampler, int filterMode, int wrapMode, bool generateMipmaps)
{
#ifdef TE_SUPPORT_METAL
    if (!ioSampler)
        return;

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device)
        return;

    MTLSamplerDescriptor *desc = [[MTLSamplerDescriptor alloc] init];
    desc.minFilter = (filterMode == 1) ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
    desc.magFilter = (filterMode == 1) ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
    desc.mipFilter = generateMipmaps
                         ? ((filterMode == 1) ? MTLSamplerMipFilterNearest : MTLSamplerMipFilterLinear)
                         : MTLSamplerMipFilterNotMipmapped;

    MTLSamplerAddressMode mode = MTLSamplerAddressModeRepeat;
    if (wrapMode == 1)
        mode = MTLSamplerAddressModeClampToEdge;
    else if (wrapMode == 2)
        mode = MTLSamplerAddressModeMirrorRepeat;
    desc.sAddressMode = mode;
    desc.tAddressMode = mode;
    desc.rAddressMode = mode;

    id<MTLSamplerState> sampler = [device newSamplerStateWithDescriptor:desc];
    if (*ioSampler)
    {
        RHIDeferredDestroyQueue::Enqueue(ReleaseMetalSamplerObjDeferred,
                                         static_cast<uint64_t>(reinterpret_cast<uintptr_t>(*ioSampler)));
    }
    *ioSampler = (__bridge_retained void *)sampler;
#endif
}

}
