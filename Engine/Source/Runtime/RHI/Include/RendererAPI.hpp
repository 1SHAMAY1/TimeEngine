#pragma once
#include "PreRequisites.h"
#include "GraphicsAPI.hpp"
#include "MathUtils.hpp"

enum class BlendFactor
{
    Zero = 0,
    One,
    SrcAlpha,
    OneMinusSrcAlpha,
    DstColor
};

class RendererAPI
{
public:
    virtual ~RendererAPI() = default;

    virtual void Init() = 0;
    virtual bool InitHeadless() { return false; }
    virtual void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) = 0;
    virtual void SetClearColor(const TEVector4 &color) = 0;
    virtual void Clear() = 0;
    virtual void DrawIndexed(uint32_t vao, uint32_t indexCount) = 0;
    virtual void DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                      uint32_t firstIndex = 0, int32_t vertexOffset = 0,
                                      uint32_t firstInstance = 0) = 0;
    virtual void DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                     uint32_t firstVertex = 0, uint32_t firstInstance = 0) = 0;
    virtual void SetBlendMode(int blendMode) = 0;
    virtual void Present() {} // No-op by default; DX11 overrides to call SwapChain->Present()

    virtual bool LoadLoader(void *(*loadProc)(const char *)) = 0;
    virtual TEString GetVersionString() = 0;
    virtual TEString GetGPUVendor() = 0;
    virtual TEString GetGPURenderer() = 0;

    virtual void GetViewport(int *viewport) = 0;
    virtual void GetClearColor(float *color) = 0;
    virtual void ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels) = 0;
    virtual void SetBlendFunc(BlendFactor src, BlendFactor dst) = 0;
    virtual void SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                      BlendFactor dstAlpha) = 0;

    // ===== GPU Hardware Timestamp Profiling (Non-Blocking Ring Buffer) =====
    virtual bool SupportsGpuTimestamps() const { return false; }
    virtual void BeginGpuProfileFrame() {}
    virtual void EndGpuProfileFrame() {}
    virtual void BeginGpuProfileScope(const char *name) { (void)name; }
    virtual void EndGpuProfileScope() {}

    TE_API static GraphicsAPI GetAPI();
    TE_API static TEScope<RendererAPI> Create();
};
