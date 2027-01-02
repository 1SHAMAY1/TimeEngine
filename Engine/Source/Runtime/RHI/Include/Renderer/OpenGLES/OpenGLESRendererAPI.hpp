#pragma once
#include "RendererAPI.hpp"

class OpenGLESRendererAPI : public RendererAPI
{
public:
    virtual ~OpenGLESRendererAPI() override;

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
    virtual bool SupportsNativeHalfVSync() const override { return true; }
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

    // GPU Hardware Timestamp Queries (EXT_disjoint_timer_query)
    virtual bool SupportsGpuTimestamps() const override;
    virtual void BeginGpuProfileFrame() override;
    virtual void EndGpuProfileFrame() override;
    virtual void BeginGpuProfileScope(const char *name) override;
    virtual void EndGpuProfileScope() override;

    virtual bool CreateSecondarySwapChain(uint32_t surfaceId, void *nativeWindowHandle, uint32_t width,
                                          uint32_t height) override;
    virtual bool BeginSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height,
                                         const TEVector4 &clearColor) override;
    virtual void EndSecondarySwapChain(uint32_t surfaceId) override;

private:
    static constexpr uint32 kGpuFrameRingSize = 3;
    static constexpr uint32 kMaxGpuScopesPerFrame = 64;

    struct GpuScopeRecord
    {
        const char *Name = nullptr;
        uint32 StartQuery = 0;
        uint32 EndQuery = 0;
        uint16 Depth = 0;
        bool Ended = false;
    };

    struct GpuFrameQueries
    {
        uint32 FrameStartQuery = 0;
        uint32 FrameEndQuery = 0;
        uint32 ScopeStartQueries[kMaxGpuScopesPerFrame] = {};
        uint32 ScopeEndQueries[kMaxGpuScopesPerFrame] = {};
        TEArray<GpuScopeRecord> ActiveScopes;
        bool Submitted = false;
    };

    void EnsureGpuQueriesInitialized();
    void ShutdownGpuQueries();

    // EXT_disjoint_timer_query function pointers resolved via LoadLoader / runtime loader
    using PFNGLGENQUERIESEXTPROC = void (*)(int, uint32 *);
    using PFNGLDELETEQUERIESEXTPROC = void (*)(int, const uint32 *);
    using PFNGLQUERYCOUNTEREXTPROC = void (*)(uint32, uint32);
    using PFNGLGETQUERYOBJECTIVEXTPROC = void (*)(uint32, uint32, int *);
    using PFNGLGETQUERYOBJECTUI64VEXTPROC = void (*)(uint32, uint32, uint64 *);

    PFNGLGENQUERIESEXTPROC m_glGenQueriesEXT = nullptr;
    PFNGLDELETEQUERIESEXTPROC m_glDeleteQueriesEXT = nullptr;
    PFNGLQUERYCOUNTEREXTPROC m_glQueryCounterEXT = nullptr;
    PFNGLGETQUERYOBJECTIVEXTPROC m_glGetQueryObjectivEXT = nullptr;
    PFNGLGETQUERYOBJECTUI64VEXTPROC m_glGetQueryObjectui64vEXT = nullptr;

    GpuFrameQueries m_GpuFrames[kGpuFrameRingSize];
    TEArray<uint32> m_OpenScopeStack;
    uint32 m_CurrentGpuSlot = 0;
    uint16 m_CurrentGpuDepth = 0;
    bool m_GpuQueriesInitialized = false;
    bool m_GpuTimestampsSupported = false;
    bool m_GpuFrameActive = false;

    TEString m_Vendor;
    TEString m_Renderer;
    TEString m_Version;
};
