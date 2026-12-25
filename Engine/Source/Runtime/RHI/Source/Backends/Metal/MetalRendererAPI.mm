#include "Renderer/Metal/MetalRendererAPI.hpp"
#include "RendererContext.hpp"
#include "Log.h"

#ifdef TE_SUPPORT_METAL
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#endif

void MetalRendererAPI::Init()
{
    TE_CORE_INFO("MetalRendererAPI initialized.");
}

bool MetalRendererAPI::InitHeadless()
{
#ifdef TE_SUPPORT_METAL
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device)
        return false;
    Init();
    return true;
#else
    return false;
#endif
}

void MetalRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
}

void MetalRendererAPI::SetClearColor(const TEVector4 &color)
{
}

void MetalRendererAPI::Clear()
{
}

void MetalRendererAPI::DrawIndexed(uint32_t vao, uint32_t indexCount)
{
    (void)vao;
    (void)indexCount;
}

void MetalRendererAPI::DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                            uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
{
    (void)vao;
    (void)indexCount;
    (void)instanceCount;
    (void)firstIndex;
    (void)vertexOffset;
    (void)firstInstance;
}

void MetalRendererAPI::DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                           uint32_t firstVertex, uint32_t firstInstance)
{
    (void)vao;
    (void)vertexCount;
    (void)instanceCount;
    (void)firstVertex;
    (void)firstInstance;
}

void MetalRendererAPI::SetBlendMode(int blendMode)
{
}

bool MetalRendererAPI::LoadLoader(void *(*loadProc)(const char *))
{
    return true;
}

TEString MetalRendererAPI::GetVersionString()
{
#ifdef TE_SUPPORT_METAL
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (device)
    {
        return TEString("Metal ") + [device name].UTF8String;
    }
#endif
    return "Metal 1.0";
}

TEString MetalRendererAPI::GetGPUVendor()
{
    return "Apple";
}

TEString MetalRendererAPI::GetGPURenderer()
{
#ifdef TE_SUPPORT_METAL
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (device)
    {
        return [device name].UTF8String;
    }
#endif
    return "Apple Metal GPU";
}

void MetalRendererAPI::GetViewport(int *viewport)
{
}

void MetalRendererAPI::GetClearColor(float *color)
{
}

static void *s_CurrentDrawableTexture = nullptr;
static void *s_CurrentCommandBuffer = nullptr;

void MetalRendererAPI::SetCurrentDrawableTexture(void *texture, void *commandBuffer)
{
    s_CurrentDrawableTexture = texture;
    s_CurrentCommandBuffer = commandBuffer;
}

void MetalRendererAPI::ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels)
{
#ifdef TE_SUPPORT_METAL
    if (!outPixels || width <= 0 || height <= 0 || !s_CurrentDrawableTexture)
        return;

    id<MTLCommandBuffer> cmdBuf = (__bridge id<MTLCommandBuffer>)s_CurrentCommandBuffer;
    if (cmdBuf && [cmdBuf status] < MTLCommandBufferStatusCompleted)
    {
        [cmdBuf waitUntilCompleted];
    }

    id<MTLTexture> tex = (__bridge id<MTLTexture>)s_CurrentDrawableTexture;
    const int texW = static_cast<int>([tex width]);
    const int texH = static_cast<int>([tex height]);
    const int srcX = Max(0, x);
    const int srcY = Max(0, y);
    const int dstOffsetX = srcX - x;
    const int dstOffsetY = srcY - y;
    const int copyW = Min(width - dstOffsetX, texW - srcX);
    const int copyH = Min(height - dstOffsetY, texH - srcY);
    if (copyW <= 0 || copyH <= 0)
        return;

    const size_t copyRowBytes = static_cast<size_t>(copyW) * 4u;
    const size_t dstRowBytes = static_cast<size_t>(width) * 4u;
    TEArray<uint8> staging;
    staging.Resize(copyRowBytes * static_cast<size_t>(copyH));

    MTLRegion region = MTLRegionMake2D(static_cast<NSUInteger>(srcX), static_cast<NSUInteger>(srcY),
                                       static_cast<NSUInteger>(copyW), static_cast<NSUInteger>(copyH));
    [tex getBytes:staging.Data() bytesPerRow:static_cast<NSUInteger>(copyRowBytes) fromRegion:region mipmapLevel:0];

    const MTLPixelFormat fmt = [tex pixelFormat];
    const bool isBGRA = (fmt == MTLPixelFormatBGRA8Unorm || fmt == MTLPixelFormatBGRA8Unorm_sRGB);
    uint8 *dstBytes = TECast<uint8 *>(outPixels);

    // Metal textures are already in standard top-down row order (row 0 = top)
    for (int row = 0; row < copyH; ++row)
    {
        const uint8 *srcRow = staging.Data() + static_cast<size_t>(row) * copyRowBytes;
        uint8 *dstRow =
            dstBytes + static_cast<size_t>(dstOffsetY + row) * dstRowBytes + static_cast<size_t>(dstOffsetX) * 4u;
        if (isBGRA)
        {
            for (int col = 0; col < copyW; ++col)
            {
                const size_t i = static_cast<size_t>(col) * 4u;
                dstRow[i + 0] = srcRow[i + 2];
                dstRow[i + 1] = srcRow[i + 1];
                dstRow[i + 2] = srcRow[i + 0];
                dstRow[i + 3] = srcRow[i + 3];
            }
        }
        else
        {
            memcpy(dstRow, srcRow, copyRowBytes);
        }
    }
#else
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)outPixels;
#endif
}

void MetalRendererAPI::SetBlendFunc(BlendFactor src, BlendFactor dst)
{
}

void MetalRendererAPI::SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                            BlendFactor dstAlpha)
{
}
