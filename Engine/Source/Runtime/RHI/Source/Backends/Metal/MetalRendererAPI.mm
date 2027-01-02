#include "Renderer/Metal/MetalRendererAPI.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "RendererContext.hpp"
#include "Time/Instrumentor.hpp"
#include "Log.h"

#ifdef TE_SUPPORT_METAL
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#endif

static void *s_CurrentDrawableTexture = nullptr;
static void *s_CurrentCommandBuffer = nullptr;
static void *s_CurrentRenderEncoder = nullptr;

// ---------------------------------------------------------------------------
// Metal GPU Hardware Timestamp Queries (MTLCounterSampleBuffer)
// ---------------------------------------------------------------------------

static constexpr uint32 kMetalGpuFrameRingSize = 3;
static constexpr uint32 kMetalMaxGpuScopesPerFrame = 64;
static constexpr uint32 kMetalSamplesPerFrame = 2 + (kMetalMaxGpuScopesPerFrame * 2);

struct MetalGpuScopeRecord
{
    const char *Name = nullptr;
    uint32 StartSampleIndex = 0;
    uint32 EndSampleIndex = 0;
    uint16 Depth = 0;
    bool Ended = false;
};

struct MetalGpuFrameSlot
{
#ifdef TE_SUPPORT_METAL
    id<MTLCounterSampleBuffer> SampleBuffer = nil;
    id<MTLCommandBuffer> CommandBuffer = nil;
#endif
    TEArray<MetalGpuScopeRecord> ActiveScopes;
    uint64 StartGpuTimestamp = 0;
    uint64 EndGpuTimestamp = 0;
    bool Submitted = false;
};

struct MetalGpuProfilerState
{
#ifdef TE_SUPPORT_METAL
    id<MTLDevice> Device = nil;
#endif
    MetalGpuFrameSlot Slots[kMetalGpuFrameRingSize];
    TEArray<uint32> OpenScopeStack;
    uint32 CurrentSlot = 0;
    uint16 CurrentDepth = 0;
    bool Initialized = false;
    bool Supported = false;
    bool FrameActive = false;
    bool UsesCounterSampleBuffer = false;
};

static void EnsureMetalGpuProfilerInitialized(MetalGpuProfilerState *state)
{
    if (!state || state->Initialized)
        return;

    state->Initialized = true;
    state->Supported = false;
    state->UsesCounterSampleBuffer = false;

#ifdef TE_SUPPORT_METAL
    if (@available(macOS 10.15, iOS 14.0, *))
    {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device)
        {
            Instrumentor::Get().SetGpuProfilingAvailable(false);
            return;
        }
        state->Device = device;

        // Check if hardware supports timestamp counter set + stage/blit boundary sampling
        id<MTLCounterSet> timestampCounterSet = nil;
        for (id<MTLCounterSet> set in device.counterSets)
        {
            if ([set.name isEqualToString:MTLCommonCounterSetTimestamp])
            {
                timestampCounterSet = set;
                break;
            }
        }

        const bool supportsStageSampling =
            [device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary];
        const bool supportsDrawSampling =
            [device supportsCounterSampling:MTLCounterSamplingPointAtDrawBoundary];

        if (timestampCounterSet && (supportsStageSampling || supportsDrawSampling))
        {
            bool allBuffersCreated = true;
            for (uint32 s = 0; s < kMetalGpuFrameRingSize; ++s)
            {
                MTLCounterSampleBufferDescriptor *desc = [[MTLCounterSampleBufferDescriptor alloc] init];
                desc.counterSet = timestampCounterSet;
                desc.storageMode = MTLStorageModeShared;
                desc.sampleCount = kMetalSamplesPerFrame;
                desc.label = [NSString stringWithFormat:@"TimeEngineGpuTimestamps_%u", s];

                NSError *err = nil;
                id<MTLCounterSampleBuffer> buf = [device newCounterSampleBufferWithDescriptor:desc error:&err];
                if (!buf || err)
                {
                    allBuffersCreated = false;
                    break;
                }
                state->Slots[s].SampleBuffer = buf;
                state->Slots[s].ActiveScopes.Reserve(kMetalMaxGpuScopesPerFrame);
            }

            if (allBuffersCreated)
            {
                state->UsesCounterSampleBuffer = true;
                state->Supported = true;
                Instrumentor::Get().SetGpuProfilingAvailable(true);
                TE_CORE_INFO("[Metal] GPU hardware timestamp queries enabled (MTLCounterSampleBuffer).");
                return;
            }
        }

        // Fallback: Metal command buffers expose GPUStartTime / GPUEndTime (non-blocking once completed)
        state->Supported = true;
        state->UsesCounterSampleBuffer = false;
        Instrumentor::Get().SetGpuProfilingAvailable(true);
        TE_CORE_INFO("[Metal] GPU hardware frame timestamps enabled (MTLCommandBuffer GPUStartTime/GPUEndTime).");
    }
    else
    {
        Instrumentor::Get().SetGpuProfilingAvailable(false);
    }
#else
    Instrumentor::Get().SetGpuProfilingAvailable(false);
#endif
}

MetalRendererAPI::MetalRendererAPI()
    : m_GpuProfiler(CreateScope<MetalGpuProfilerState>())
{
}

MetalRendererAPI::~MetalRendererAPI() { RHIDeferredDestroyQueue::FlushAll(); }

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

void MetalRendererAPI::SetCurrentDrawableTexture(void *texture, void *commandBuffer)
{
    s_CurrentDrawableTexture = texture;
    s_CurrentCommandBuffer = commandBuffer;
}

void MetalRendererAPI::SetCurrentRenderEncoder(void *encoder) { s_CurrentRenderEncoder = encoder; }

void *MetalRendererAPI::GetDevice()
{
#ifdef TE_SUPPORT_METAL
    static id<MTLDevice> s_CachedDevice = nil;
    if (!s_CachedDevice)
        s_CachedDevice = MTLCreateSystemDefaultDevice();
    return (__bridge void *)s_CachedDevice;
#else
    return nullptr;
#endif
}

void *MetalRendererAPI::GetCurrentRenderEncoder() { return s_CurrentRenderEncoder; }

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

bool MetalRendererAPI::SupportsGpuTimestamps() const
{
#ifdef TE_SUPPORT_METAL
    if (m_GpuProfiler && m_GpuProfiler->Initialized)
        return m_GpuProfiler->Supported;
    if (@available(macOS 10.15, iOS 14.0, *))
        return true;
#endif
    return false;
}

void MetalRendererAPI::BeginGpuProfileFrame()
{
    if (!m_GpuProfiler)
        return;

    EnsureMetalGpuProfilerInitialized(m_GpuProfiler.get());
    if (!m_GpuProfiler->Supported)
        return;

#ifdef TE_SUPPORT_METAL
    // Resolve oldest slot (2 frames behind) without blocking the GPU pipeline
    uint32 readSlot = (m_GpuProfiler->CurrentSlot + 1) % kMetalGpuFrameRingSize;
    MetalGpuFrameSlot &readFrame = m_GpuProfiler->Slots[readSlot];
    if (readFrame.Submitted)
    {
        const bool cmdDone =
            !readFrame.CommandBuffer || [readFrame.CommandBuffer status] >= MTLCommandBufferStatusCompleted;
        if (cmdDone)
        {
            uint64 frameStartNs = 0;
            bool recordedFrame = false;

            if (m_GpuProfiler->UsesCounterSampleBuffer && readFrame.SampleBuffer)
            {
                if (@available(macOS 10.15, iOS 14.0, *))
                {
                    NSData *data = [readFrame.SampleBuffer resolveCounterRange:NSMakeRange(0, kMetalSamplesPerFrame)];
                    if (data && data.length >= sizeof(MTLCounterResultTimestamp) * 2)
                    {
                        const MTLCounterResultTimestamp *results =
                            reinterpret_cast<const MTLCounterResultTimestamp *>(data.bytes);
                        frameStartNs = results[0].timestamp;
                        uint64 frameEndNs = results[1].timestamp;
                        if (frameEndNs >= frameStartNs && frameStartNs != MTLCounterErrorValue &&
                            frameEndNs != MTLCounterErrorValue)
                        {
                            float32 frameGpuMs = TECast<float32>(frameEndNs - frameStartNs) / 1000000.0f;
                            Instrumentor::Get().RecordGpuFrameTime(frameGpuMs);
                            recordedFrame = true;

                            for (size_t i = 0; i < readFrame.ActiveScopes.Num(); ++i)
                            {
                                const MetalGpuScopeRecord &rec = readFrame.ActiveScopes[i];
                                if (!rec.Ended || rec.EndSampleIndex >= kMetalSamplesPerFrame)
                                    continue;
                                uint64 sNs = results[rec.StartSampleIndex].timestamp;
                                uint64 eNs = results[rec.EndSampleIndex].timestamp;
                                if (eNs >= sNs && sNs != MTLCounterErrorValue && eNs != MTLCounterErrorValue)
                                {
                                    float32 durMs = TECast<float32>(eNs - sNs) / 1000000.0f;
                                    int64 relStartUs =
                                        (sNs >= frameStartNs) ? TECast<int64>((sNs - frameStartNs) / 1000) : 0;
                                    Instrumentor::Get().RecordGpuScope(rec.Name, durMs, relStartUs, rec.Depth);
                                }
                            }
                        }
                    }
                }
            }

            if (!recordedFrame && readFrame.CommandBuffer)
            {
                CFTimeInterval gpuStart = [readFrame.CommandBuffer GPUStartTime];
                CFTimeInterval gpuEnd = [readFrame.CommandBuffer GPUEndTime];
                if (gpuEnd >= gpuStart && gpuStart > 0.0)
                {
                    float32 frameGpuMs = TECast<float32>((gpuEnd - gpuStart) * 1000.0);
                    Instrumentor::Get().RecordGpuFrameTime(frameGpuMs);
                }
            }

            readFrame.CommandBuffer = nil;
            readFrame.Submitted = false;
            readFrame.ActiveScopes.Clear();
        }
    }

    MetalGpuFrameSlot &cur = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    cur.ActiveScopes.Clear();
    cur.CommandBuffer = s_CurrentCommandBuffer ? (__bridge id<MTLCommandBuffer>)s_CurrentCommandBuffer : nil;
    cur.Submitted = false;
    m_GpuProfiler->OpenScopeStack.Clear();
    m_GpuProfiler->CurrentDepth = 0;
    m_GpuProfiler->FrameActive = true;
#endif
}

void MetalRendererAPI::EndGpuProfileFrame()
{
    if (!m_GpuProfiler || !m_GpuProfiler->Supported || !m_GpuProfiler->FrameActive)
        return;

#ifdef TE_SUPPORT_METAL
    MetalGpuFrameSlot &cur = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    if (!cur.CommandBuffer && s_CurrentCommandBuffer)
        cur.CommandBuffer = (__bridge id<MTLCommandBuffer>)s_CurrentCommandBuffer;
    cur.Submitted = (cur.CommandBuffer != nil) || m_GpuProfiler->UsesCounterSampleBuffer;
#endif

    m_GpuProfiler->FrameActive = false;
    m_GpuProfiler->OpenScopeStack.Clear();
    m_GpuProfiler->CurrentDepth = 0;
    m_GpuProfiler->CurrentSlot = (m_GpuProfiler->CurrentSlot + 1) % kMetalGpuFrameRingSize;
}

void MetalRendererAPI::BeginGpuProfileScope(const char *name)
{
    if (!m_GpuProfiler || !m_GpuProfiler->Supported || !m_GpuProfiler->FrameActive || !name)
        return;

    MetalGpuFrameSlot &cur = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    if (cur.ActiveScopes.Num() >= kMetalMaxGpuScopesPerFrame)
        return;

    uint32 idx = TECast<uint32>(cur.ActiveScopes.Num());
    MetalGpuScopeRecord rec;
    rec.Name = name;
    rec.StartSampleIndex = 2 + (idx * 2);
    rec.EndSampleIndex = rec.StartSampleIndex + 1;
    rec.Depth = m_GpuProfiler->CurrentDepth++;
    rec.Ended = false;
    cur.ActiveScopes.Add(rec);
    m_GpuProfiler->OpenScopeStack.Add(idx);
}

void MetalRendererAPI::EndGpuProfileScope()
{
    if (!m_GpuProfiler || !m_GpuProfiler->Supported || !m_GpuProfiler->FrameActive ||
        m_GpuProfiler->OpenScopeStack.IsEmpty())
        return;

    uint32 idx = m_GpuProfiler->OpenScopeStack[m_GpuProfiler->OpenScopeStack.Num() - 1];
    m_GpuProfiler->OpenScopeStack.RemoveAt(m_GpuProfiler->OpenScopeStack.Num() - 1);
    if (m_GpuProfiler->CurrentDepth > 0)
        m_GpuProfiler->CurrentDepth--;

    MetalGpuFrameSlot &cur = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    if (idx < cur.ActiveScopes.Num())
        cur.ActiveScopes[idx].Ended = true;
}
