#pragma once
#include "RendererAPI.hpp"

struct VulkanGpuProfilerState;

class VulkanRendererAPI : public RendererAPI
{
public:
    VulkanRendererAPI();
    virtual ~VulkanRendererAPI() override;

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
    virtual void Present() override;
    virtual float GetRefreshIntervalMs() const override;

    virtual bool LoadLoader(void *(*loadProc)(const char *)) override;
    virtual TEString GetVersionString() override;
    virtual TEString GetGPUVendor() override;
    virtual TEString GetGPURenderer() override;

    virtual void GetViewport(int *viewport) override;
    virtual void GetClearColor(float *color) override;
    virtual void ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels) override;
    virtual void SetBlendFunc(BlendFactor src, BlendFactor dst) override;
    virtual void SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                      BlendFactor dstAlpha) override;

    virtual bool SupportsGpuTimestamps() const override;
    virtual void BeginGpuProfileFrame() override;
    virtual void EndGpuProfileFrame() override;
    virtual void BeginGpuProfileScope(const char *name) override;
    virtual void EndGpuProfileScope() override;

private:
    void EnsureGpuQueriesInitialized();
    void ShutdownGpuQueries();

    TEVector4 m_ClearColor = {0.04f, 0.05f, 0.08f, 1.0f};
    int m_ViewportX = 0;
    int m_ViewportY = 0;
    int m_ViewportW = 1280;
    int m_ViewportH = 720;
    int m_BlendMode = 0;
    BlendFactor m_SrcRGB = BlendFactor::SrcAlpha;
    BlendFactor m_DstRGB = BlendFactor::OneMinusSrcAlpha;
    BlendFactor m_SrcAlpha = BlendFactor::One;
    BlendFactor m_DstAlpha = BlendFactor::Zero;

    TEScope<VulkanGpuProfilerState> m_GpuProfiler;
};
