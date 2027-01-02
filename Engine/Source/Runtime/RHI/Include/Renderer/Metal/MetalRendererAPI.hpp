#pragma once
#include "RendererAPI.hpp"

struct MetalGpuProfilerState;

class MetalRendererAPI : public RendererAPI
{
public:
    MetalRendererAPI();
    virtual ~MetalRendererAPI() override;

    virtual void Init() override;
    virtual bool InitHeadless() override;
    virtual void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) override;
    virtual void SetClearColor(const TEVector4 &color) override;
    virtual void Clear() override;
    virtual void DrawIndexed(uint32_t vao, uint32_t indexCount) override;
    virtual void DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                      uint32_t firstIndex = 0, int32_t vertexOffset = 0,
                                      uint32_t firstInstance = 0) override;
    virtual void DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                     uint32_t firstVertex = 0, uint32_t firstInstance = 0) override;
    virtual void SetBlendMode(int blendMode) override;

    virtual bool LoadLoader(void *(*loadProc)(const char *)) override;
    virtual TEString GetVersionString() override;
    virtual TEString GetGPUVendor() override;
    virtual TEString GetGPURenderer() override;

    virtual void GetViewport(int *viewport) override;
    virtual void GetClearColor(float *color) override;
    virtual void ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels) override;
    static void SetCurrentDrawableTexture(void *texture, void *commandBuffer = nullptr);
    static void SetCurrentRenderEncoder(void *encoder);
    static void *GetDevice();
    static void *GetCurrentRenderEncoder();
    virtual void SetBlendFunc(BlendFactor src, BlendFactor dst) override;
    virtual void SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                      BlendFactor dstAlpha) override;

    // GPU Hardware Timestamp Queries (MTLCounterSampleBuffer)
    virtual bool SupportsGpuTimestamps() const override;
    virtual void BeginGpuProfileFrame() override;
    virtual void EndGpuProfileFrame() override;
    virtual void BeginGpuProfileScope(const char *name) override;
    virtual void EndGpuProfileScope() override;

private:
    TEScope<MetalGpuProfilerState> m_GpuProfiler;
};
