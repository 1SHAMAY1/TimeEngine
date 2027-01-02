#pragma once
#include "IWindow.hpp"
#include "RendererAPI.hpp"

// Forward-declare D3D11 COM types to avoid pulling windows.h into headers.
// These are pointer-only uses so incomplete types are sufficient.
struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;
struct ID3D11Texture2D;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct ID3D11Query;

// Central D3D11 device context shared by all DX11 resource classes.
// Populated by DirectX11RendererAPI::InitWithWindow().
struct DX11Context
{
    ID3D11Device *Device = nullptr;
    ID3D11DeviceContext *DeviceContext = nullptr;
    IDXGISwapChain *SwapChain = nullptr;
    ID3D11RenderTargetView *RenderTargetView = nullptr;
    ID3D11DepthStencilView *DepthStencilView = nullptr;
    ID3D11Texture2D *DepthStencilTex = nullptr;

    static DX11Context &Get()
    {
        static DX11Context s_Instance;
        return s_Instance;
    }
};

class DirectX11RendererAPI : public RendererAPI
{
public:
    virtual ~DirectX11RendererAPI() override;

    // Init() satisfies the RendererAPI interface (no-op for D3D11).
    // Call InitWithWindow() after the GLFW window is created to build the swap chain.
    virtual void Init() override;
    virtual bool InitHeadless() override;
    void InitWithWindow(void *hwnd, uint32_t width, uint32_t height);

    virtual void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) override;
    virtual void SetClearColor(const TEVector4 &color) override;
    virtual void Clear() override;
    virtual void DrawIndexed(uint32_t vao, uint32_t indexCount) override;
    virtual void DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                      uint32_t firstIndex = 0, int32_t vertexOffset = 0,
                                      uint32_t firstInstance = 0) override;
    virtual void DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                     uint32_t firstVertex = 0, uint32_t firstInstance = 0) override;
    struct TE_API PresentParams
    {
        uint32_t SyncInterval = 0u;
        bool UseAllowTearing = false;
    };

    TE_API static PresentParams SelectPresentParams(EVSyncMode mode, bool allowTearingSupported);

    virtual void SetBlendMode(int blendMode) override;
    virtual void SetWireframe(bool enabled) override;
    virtual void Present() override;
    virtual bool SupportsNativeHalfVSync() const override { return true; }
    virtual float GetRefreshIntervalMs() const override { return m_RefreshIntervalMs; }
    virtual float GetLastPresentWaitMs() const override { return m_LastPresentWaitMs; }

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

    virtual bool CreateSecondarySwapChain(uint32_t surfaceId, void *nativeWindowHandle, uint32_t width,
                                          uint32_t height) override;
    virtual void ResizeSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height) override;
    virtual bool BeginSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height,
                                         const TEVector4 &clearColor) override;
    virtual void EndSecondarySwapChain(uint32_t surfaceId) override;
    virtual void PresentSecondarySwapChain(uint32_t surfaceId) override;
    virtual void DestroySecondarySwapChain(uint32_t surfaceId) override;
    virtual void DestroyAllSecondarySwapChains() override;

private:
    static constexpr uint32 kGpuFrameRingSize = 3;
    static constexpr uint32 kMaxGpuScopesPerFrame = 64;

    struct DX11GpuScopeRecord
    {
        const char *Name = "";
        ID3D11Query *StartQuery = nullptr;
        ID3D11Query *EndQuery = nullptr;
        uint16 Depth = 0;
        bool Ended = false;
    };

    struct DX11GpuFrameQueries
    {
        ID3D11Query *DisjointQuery = nullptr;
        ID3D11Query *FrameStartQuery = nullptr;
        ID3D11Query *FrameEndQuery = nullptr;
        TEArray<ID3D11Query *> ScopeStartQueries;
        TEArray<ID3D11Query *> ScopeEndQueries;
        TEArray<DX11GpuScopeRecord> ActiveScopes;
        bool Submitted = false;
    };

    void EnsureGpuQueriesInitialized();
    void ShutdownGpuQueries();

    void CreateRenderTargetView();
    void CreateDepthStencilView(uint32_t width, uint32_t height);
    void ReleaseRenderTargets();
    void RefreshMonitorInterval();
    // NOTE: ToDXBlend is a file-local free function in the .cpp (requires D3D11_BLEND from d3d11.h)

    TEVector4 m_ClearColor = {0.1f, 0.1f, 0.1f, 1.0f};
    int m_ViewportX = 0;
    int m_ViewportY = 0;
    uint32_t m_ViewportW = 0;
    uint32_t m_ViewportH = 0;
    TEString m_GPUDescription;
    void *m_WindowHandle = nullptr;
    bool m_AllowTearing = false;
    bool m_UsingFlipModel = false;
    float m_RefreshIntervalMs = 16.6667f;
    float m_LastPresentWaitMs = 0.0f;
    bool m_HasLastMonitorQuery = false;
    TETimePoint m_LastMonitorQueryTime;

    ID3D11DepthStencilState *m_DepthStateEnabled = nullptr;
    ID3D11DepthStencilState *m_DepthStateDisabled = nullptr;
    ID3D11RasterizerState *m_RasterizerState = nullptr;
    ID3D11RasterizerState *m_RasterizerWireframeState = nullptr;
    bool m_WireframeEnabled = false;

    struct DX11SecondarySurface
    {
        IDXGISwapChain *SwapChain = nullptr;
        ID3D11RenderTargetView *RenderTargetView = nullptr;
        uint32_t Width = 0u;
        uint32_t Height = 0u;
    };

    bool m_GpuQueriesInitialized = false;
    bool m_GpuTimestampsSupported = false;
    bool m_GpuFrameActive = false;
    uint32 m_CurrentGpuSlot = 0;
    uint16 m_CurrentGpuDepth = 0;
    TEArray<uint32> m_OpenScopeStack;
    DX11GpuFrameQueries m_GpuFrames[kGpuFrameRingSize];
    TEMap<uint32_t, DX11SecondarySurface> m_SecondarySurfaces;
};
