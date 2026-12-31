#include "PreRequisites.h"
#include "Settings/GeneralEngineSettings.hpp"

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)

// Windows headers MUST come first to avoid macro pollution when other headers are included
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <dxgi1_5.h>
#include <wrl/client.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

// Engine headers after Windows/D3D11
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "Renderer/DirectX11/DirectX11Shader.hpp"
#include "Renderer/DirectX11/DirectX11Texture.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#ifdef TE_SUPPORT_OPENGL
#include "Renderer/OpenGL/OpenGLRendererAPI.hpp"
#endif
#if defined(TE_PLATFORM_MOBILE) && defined(TE_SUPPORT_OPENGLES)
#include "Renderer/OpenGLES/OpenGLESRendererAPI.hpp"
#endif
#include "RendererContext.hpp"
#ifdef TE_SUPPORT_VULKAN
#include "Renderer/Vulkan/VulkanRendererAPI.hpp"
#endif
#include "Log.h"
#include "Time/Instrumentor.hpp"

// -------------------------------------------------------------------------
//  File-local helper: BlendFactor -> D3D11_BLEND
//  Kept here (not in the header) because D3D11_BLEND requires d3d11.h
// -------------------------------------------------------------------------
static D3D11_BLEND ToDXBlend(BlendFactor factor)
{
    switch (factor)
    {
    case BlendFactor::Zero:
        return D3D11_BLEND_ZERO;
    case BlendFactor::One:
        return D3D11_BLEND_ONE;
    case BlendFactor::SrcAlpha:
        return D3D11_BLEND_SRC_ALPHA;
    case BlendFactor::OneMinusSrcAlpha:
        return D3D11_BLEND_INV_SRC_ALPHA;
    case BlendFactor::DstColor:
        return D3D11_BLEND_DEST_COLOR;
    }
    return D3D11_BLEND_ONE;
}

// -------------------------------------------------------------------------
//  Lifecycle
// -------------------------------------------------------------------------
DirectX11RendererAPI::~DirectX11RendererAPI()
{
    ShutdownGpuQueries();
    DirectX11ShutdownTextureSamplers();
    if (m_RasterizerState)
    {
        m_RasterizerState->Release();
        m_RasterizerState = nullptr;
    }
    if (m_RasterizerWireframeState)
    {
        m_RasterizerWireframeState->Release();
        m_RasterizerWireframeState = nullptr;
    }
    if (m_DepthStateEnabled)
    {
        m_DepthStateEnabled->Release();
        m_DepthStateEnabled = nullptr;
    }
    if (m_DepthStateDisabled)
    {
        m_DepthStateDisabled->Release();
        m_DepthStateDisabled = nullptr;
    }
    DestroyAllSecondarySwapChains();
    ReleaseRenderTargets();
    DX11Context &ctx = DX11Context::Get();
    if (ctx.DeviceContext)
    {
        ctx.DeviceContext->ClearState();
        ctx.DeviceContext->Flush();
    }
    RHIDeferredDestroyQueue::FlushAll();
    if (ctx.SwapChain)
    {
        ctx.SwapChain->Release();
        ctx.SwapChain = nullptr;
    }
    if (ctx.DeviceContext)
    {
        ctx.DeviceContext->Release();
        ctx.DeviceContext = nullptr;
    }
    if (ctx.Device)
    {
        ctx.Device->Release();
        ctx.Device = nullptr;
    }
}

void DirectX11RendererAPI::Init()
{
    // No-op: InitWithWindow() is called from WindowsWindow after HWND is available.
}

bool DirectX11RendererAPI::InitHeadless()
{
    DX11Context &ctx = DX11Context::Get();
    if (ctx.Device && ctx.DeviceContext)
        return true;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};

    HRESULT hr =
        D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevels, ARRAYSIZE(featureLevels),
                          D3D11_SDK_VERSION, &ctx.Device, &featureLevel, &ctx.DeviceContext);
    if (FAILED(hr))
    {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, featureLevels, ARRAYSIZE(featureLevels),
                               D3D11_SDK_VERSION, &ctx.Device, &featureLevel, &ctx.DeviceContext);
    }
    if (FAILED(hr) || !ctx.Device || !ctx.DeviceContext)
        return false;

    D3D11_RASTERIZER_DESC rasterDesc = {};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.DepthClipEnable = TRUE;
    ctx.Device->CreateRasterizerState(&rasterDesc, &m_RasterizerState);
    if (m_RasterizerState)
        ctx.DeviceContext->RSSetState(m_RasterizerState);

    D3D11_DEPTH_STENCIL_DESC dsEnabledDesc = {};
    dsEnabledDesc.DepthEnable = TRUE;
    dsEnabledDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsEnabledDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    ctx.Device->CreateDepthStencilState(&dsEnabledDesc, &m_DepthStateEnabled);

    D3D11_DEPTH_STENCIL_DESC dsDisabledDesc = {};
    dsDisabledDesc.DepthEnable = FALSE;
    dsDisabledDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsDisabledDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    ctx.Device->CreateDepthStencilState(&dsDisabledDesc, &m_DepthStateDisabled);
    if (m_DepthStateDisabled)
        ctx.DeviceContext->OMSetDepthStencilState(m_DepthStateDisabled, 1);

    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    ID3D11BlendState *blendState = nullptr;
    if (SUCCEEDED(ctx.Device->CreateBlendState(&blendDesc, &blendState)) && blendState)
    {
        ctx.DeviceContext->OMSetBlendState(blendState, nullptr, 0xFFFFFFFF);
        blendState->Release();
    }

    return true;
}

DirectX11RendererAPI::PresentParams DirectX11RendererAPI::SelectPresentParams(EVSyncMode mode,
                                                                              bool allowTearingSupported)
{
    PresentParams out;
    switch (mode)
    {
    case EVSyncMode::Off:
        out.SyncInterval = 0u;
        out.UseAllowTearing = allowTearingSupported;
        break;
    case EVSyncMode::On:
        out.SyncInterval = 1u;
        out.UseAllowTearing = false;
        break;
    case EVSyncMode::Half:
        out.SyncInterval = 2u;
        out.UseAllowTearing = false;
        break;
    }
    return out;
}

void DirectX11RendererAPI::RefreshMonitorInterval()
{
    float detected = 16.6667f;
    if (m_WindowHandle)
    {
        HMONITOR hMon = MonitorFromWindow(static_cast<HWND>(m_WindowHandle), MONITOR_DEFAULTTOPRIMARY);
        if (hMon)
        {
            MONITORINFOEXW mi = {};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(hMon, &mi))
            {
                DEVMODEW dm = {};
                dm.dmSize = sizeof(dm);
                if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 24 &&
                    dm.dmDisplayFrequency <= 500)
                {
                    detected = 1000.0f / static_cast<float>(dm.dmDisplayFrequency);
                }
            }
        }
    }
    m_RefreshIntervalMs = detected;
    m_LastMonitorQueryTime = TETimePoint::Now();
    m_HasLastMonitorQuery = true;
}

void DirectX11RendererAPI::Present()
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.SwapChain)
        return;

    const TETimePoint presentStart = TETimePoint::Now();
    if (!m_HasLastMonitorQuery || (presentStart - m_LastMonitorQueryTime).AsSecondsF() >= 1.0f)
        RefreshMonitorInterval();

    const PresentParams params =
        SelectPresentParams(GeneralEngineSettings::Get().GetVSyncMode(), m_UsingFlipModel && m_AllowTearing);
    const UINT presentFlags = params.UseAllowTearing ? DXGI_PRESENT_ALLOW_TEARING : 0u;
    ctx.SwapChain->Present(params.SyncInterval, presentFlags);

    const TETimePoint presentEnd = TETimePoint::Now();
    m_LastPresentWaitMs = (presentEnd - presentStart).AsMillisecondsF();

    // DXGI_SWAP_EFFECT_FLIP_DISCARD unbinds the backbuffer RTV on Present(); rebind immediately for the next frame.
    if (m_UsingFlipModel && ctx.DeviceContext && ctx.RenderTargetView)
        ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
}

void DirectX11RendererAPI::InitWithWindow(void *hwnd, uint32_t width, uint32_t height)
{
    DX11Context &ctx = DX11Context::Get();
    m_WindowHandle = hwnd;
    m_ViewportW = width;
    m_ViewportH = height;

    // Detect DXGI 1.5 variable refresh / tearing support for modern FLIP_DISCARD presentation
    BOOL allowTearing = FALSE;
    IDXGIFactory5 *factory5 = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory5), reinterpret_cast<void **>(&factory5))) && factory5)
    {
        if (FAILED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTearing,
                                                 sizeof(allowTearing))))
            allowTearing = FALSE;
        factory5->Release();
    }
    m_AllowTearing = (allowTearing == TRUE);
    m_UsingFlipModel = true;

    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = width;
    scd.BufferDesc.Height = height;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 0;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = static_cast<HWND>(hwnd);
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Flags = m_AllowTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};

    UINT createFlags = 0;
#if defined(_DEBUG) || defined(TE_DEBUG)
    createFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createFlags, featureLevels,
                                               ARRAYSIZE(featureLevels), D3D11_SDK_VERSION, &scd, &ctx.SwapChain,
                                               &ctx.Device, &featureLevel, &ctx.DeviceContext);

    if (FAILED(hr))
    {
        m_UsingFlipModel = false;
        m_AllowTearing = false;
        TE_CORE_ERROR("[DirectX11] FLIP_DISCARD D3D11CreateDeviceAndSwapChain failed (0x{0}); refusing legacy fallback.",
                      TEString::ToHex(static_cast<uint32_t>(hr)));
        return;
    }

    // Query host monitor refresh rate for accurate Adaptive VSync budget
    RefreshMonitorInterval();

    TE_CORE_INFO("[DirectX11] SwapChain ready (FlipDiscard={0}, AllowTearing={1}, RefreshMs={2})",
                 m_UsingFlipModel ? 1 : 0, m_AllowTearing ? 1 : 0, m_RefreshIntervalMs);

    // Retrieve GPU description via DXGI
    IDXGIDevice *dxgiDevice = nullptr;
    IDXGIAdapter *dxgiAdapter = nullptr;
    if (SUCCEEDED(ctx.Device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxgiDevice))))
    {
        if (SUCCEEDED(dxgiDevice->GetAdapter(&dxgiAdapter)))
        {
            DXGI_ADAPTER_DESC desc;
            if (SUCCEEDED(dxgiAdapter->GetDesc(&desc)))
            {
                m_GPUDescription = TEString::FromWide(desc.Description);
            }
            dxgiAdapter->Release();
        }
        dxgiDevice->Release();
    }

    CreateRenderTargetView();
    CreateDepthStencilView(width, height);
    SetViewport(0, 0, width, height);

    // Initialize 2D Non-Culling Rasterizer State
    D3D11_RASTERIZER_DESC rasterDesc = {};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.FrontCounterClockwise = FALSE;
    rasterDesc.DepthClipEnable = TRUE;
    rasterDesc.ScissorEnable = FALSE;
    rasterDesc.MultisampleEnable = FALSE;
    rasterDesc.AntialiasedLineEnable = FALSE;
    ctx.Device->CreateRasterizerState(&rasterDesc, &m_RasterizerState);
    if (m_RasterizerState)
        ctx.DeviceContext->RSSetState(m_RasterizerState);

    // Initialize Depth-Stencil States
    D3D11_DEPTH_STENCIL_DESC dsEnabledDesc = {};
    dsEnabledDesc.DepthEnable = TRUE;
    dsEnabledDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsEnabledDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    ctx.Device->CreateDepthStencilState(&dsEnabledDesc, &m_DepthStateEnabled);

    D3D11_DEPTH_STENCIL_DESC dsDisabledDesc = {};
    dsDisabledDesc.DepthEnable = FALSE;
    dsDisabledDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsDisabledDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    ctx.Device->CreateDepthStencilState(&dsDisabledDesc, &m_DepthStateDisabled);

    if (m_DepthStateEnabled)
        ctx.DeviceContext->OMSetDepthStencilState(m_DepthStateEnabled, 1);

    // Default alpha blending state
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    ID3D11BlendState *blendState = nullptr;
    ctx.Device->CreateBlendState(&blendDesc, &blendState);
    ctx.DeviceContext->OMSetBlendState(blendState, nullptr, 0xFFFFFFFF);
    blendState->Release();

    // Initial clear and present to dark color prevents unpainted frame flash
    const float clearColor[4] = {0.04f, 0.05f, 0.08f, 1.0f};
    if (ctx.RenderTargetView)
        ctx.DeviceContext->ClearRenderTargetView(ctx.RenderTargetView, clearColor);
    if (ctx.DepthStencilView)
        ctx.DeviceContext->ClearDepthStencilView(ctx.DepthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f,
                                                 0);
    if (ctx.SwapChain)
    {
        ctx.SwapChain->Present(0, 0);
        if (m_UsingFlipModel && ctx.DeviceContext && ctx.RenderTargetView)
            ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
    }
}

// -------------------------------------------------------------------------
//  Private helpers
// -------------------------------------------------------------------------
void DirectX11RendererAPI::CreateRenderTargetView()
{
    DX11Context &ctx = DX11Context::Get();
    ID3D11Texture2D *backBuffer = nullptr;
    ctx.SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&backBuffer));
    ctx.Device->CreateRenderTargetView(backBuffer, nullptr, &ctx.RenderTargetView);
    backBuffer->Release();
    ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
}

void DirectX11RendererAPI::CreateDepthStencilView(uint32_t width, uint32_t height)
{
    DX11Context &ctx = DX11Context::Get();

    D3D11_TEXTURE2D_DESC depthDesc = {};
    depthDesc.Width = width;
    depthDesc.Height = height;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.SampleDesc.Quality = 0;
    depthDesc.Usage = D3D11_USAGE_DEFAULT;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    ctx.Device->CreateTexture2D(&depthDesc, nullptr, &ctx.DepthStencilTex);

    D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
    dsvDesc.Format = depthDesc.Format;
    dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    ctx.Device->CreateDepthStencilView(ctx.DepthStencilTex, &dsvDesc, &ctx.DepthStencilView);

    ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
}

void DirectX11RendererAPI::ReleaseRenderTargets()
{
    DX11Context &ctx = DX11Context::Get();
    if (ctx.DepthStencilView)
    {
        ctx.DepthStencilView->Release();
        ctx.DepthStencilView = nullptr;
    }
    if (ctx.DepthStencilTex)
    {
        ctx.DepthStencilTex->Release();
        ctx.DepthStencilTex = nullptr;
    }
    if (ctx.RenderTargetView)
    {
        ctx.RenderTargetView->Release();
        ctx.RenderTargetView = nullptr;
    }
}

// -------------------------------------------------------------------------
//  RendererAPI interface implementation
// -------------------------------------------------------------------------
void DirectX11RendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    DX11Context &ctx = DX11Context::Get();

    bool renderingToBackbuffer = true;
    if (ctx.DeviceContext)
    {
        ID3D11RenderTargetView *curRTV = nullptr;
        ctx.DeviceContext->OMGetRenderTargets(1, &curRTV, nullptr);
        if (curRTV)
        {
            renderingToBackbuffer = (curRTV == ctx.RenderTargetView);
            curRTV->Release();
        }
    }

    // Only resize the swapchain when rendering directly to the backbuffer (never when an offscreen FBO is bound).
    if (renderingToBackbuffer)
    {
        if (ctx.SwapChain && width > 0 && height > 0 && (width != m_ViewportW || height != m_ViewportH))
        {
            m_ViewportW = width;
            m_ViewportH = height;

            if (ctx.DeviceContext)
            {
                ID3D11RenderTargetView *nullRTV[1] = {nullptr};
                ctx.DeviceContext->OMSetRenderTargets(1, nullRTV, nullptr);
            }

            ReleaseRenderTargets();

            const UINT swapFlags = (m_UsingFlipModel && m_AllowTearing) ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;
            HRESULT hr = ctx.SwapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, swapFlags);
            if (SUCCEEDED(hr))
            {
                CreateRenderTargetView();
                CreateDepthStencilView(width, height);
                if (ctx.DeviceContext && ctx.RenderTargetView)
                    ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
            }
        }

        m_ViewportX = static_cast<int>(x);
        m_ViewportY = static_cast<int>(y);
        m_ViewportW = width;
        m_ViewportH = height;
    }

    if (!ctx.DeviceContext)
        return;

    D3D11_VIEWPORT vp = {};
    vp.TopLeftX = static_cast<float>(x);
    vp.TopLeftY = static_cast<float>(y);
    vp.Width = static_cast<float>(width);
    vp.Height = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ctx.DeviceContext->RSSetViewports(1, &vp);
}

void DirectX11RendererAPI::SetClearColor(const TEVector4 &color) { m_ClearColor = color; }

void DirectX11RendererAPI::Clear()
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    TEFixedArray<ID3D11RenderTargetView *, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT> currentRTV{};
    ID3D11DepthStencilView *currentDSV = nullptr;
    ctx.DeviceContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, currentRTV.Data(), &currentDSV);

    TEFixedArray<float, 4> c = {m_ClearColor.x, m_ClearColor.y, m_ClearColor.z, m_ClearColor.w};
    bool clearedAny = false;

    for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
    {
        if (currentRTV[i])
        {
            ctx.DeviceContext->ClearRenderTargetView(currentRTV[i], c.Data());
            currentRTV[i]->Release();
            clearedAny = true;
        }
    }
    if (currentDSV)
    {
        ctx.DeviceContext->ClearDepthStencilView(currentDSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        currentDSV->Release();
    }

    if (!clearedAny && ctx.RenderTargetView)
    {
        ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
        ctx.DeviceContext->ClearRenderTargetView(ctx.RenderTargetView, c.Data());
        if (ctx.DepthStencilView)
            ctx.DeviceContext->ClearDepthStencilView(ctx.DepthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
                                                     1.0f, 0);
    }
}

void DirectX11RendererAPI::DrawIndexed(uint32_t /*vao*/, uint32_t indexCount)
{
    DirectX11Shader::FlushActiveShader();
    DX11Context::Get().DeviceContext->DrawIndexed(indexCount, 0, 0);
}

void DirectX11RendererAPI::DrawIndexedInstanced(uint32_t /*vao*/, uint32_t indexCount, uint32_t instanceCount,
                                                uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
{
    if (instanceCount == 0 || indexCount == 0)
        return;

    DirectX11Shader::FlushActiveShader();
    DX11Context::Get().DeviceContext->DrawIndexedInstanced(indexCount, instanceCount, firstIndex, vertexOffset,
                                                           firstInstance);
}

void DirectX11RendererAPI::DrawArraysInstanced(uint32_t /*vao*/, uint32_t vertexCount, uint32_t instanceCount,
                                               uint32_t firstVertex, uint32_t firstInstance)
{
    if (instanceCount == 0 || vertexCount == 0)
        return;

    DirectX11Shader::FlushActiveShader();
    DX11Context::Get().DeviceContext->DrawInstanced(vertexCount, instanceCount, firstVertex, firstInstance);
}

void DirectX11RendererAPI::SetBlendMode(int blendMode)
{
    DX11Context &ctx = DX11Context::Get();
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    if (blendMode == 1)
    { // Additive
        blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
        blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
        if (m_DepthStateDisabled)
            ctx.DeviceContext->OMSetDepthStencilState(m_DepthStateDisabled, 1);
    }
    else if (blendMode == 2)
    { // Multiplicative
        blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_DEST_COLOR;
        blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ZERO;
        if (m_DepthStateDisabled)
            ctx.DeviceContext->OMSetDepthStencilState(m_DepthStateDisabled, 1);
    }
    else
    { // Normal alpha
        blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        if (m_DepthStateEnabled)
            ctx.DeviceContext->OMSetDepthStencilState(m_DepthStateEnabled, 1);
    }

    ID3D11BlendState *bs = nullptr;
    ctx.Device->CreateBlendState(&blendDesc, &bs);
    ctx.DeviceContext->OMSetBlendState(bs, nullptr, 0xFFFFFFFF);
    bs->Release();
}

void DirectX11RendererAPI::SetWireframe(bool enabled)
{
    if (m_WireframeEnabled == enabled)
        return;

    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || !ctx.DeviceContext)
        return;

    if (enabled && !m_RasterizerWireframeState)
    {
        D3D11_RASTERIZER_DESC rasterDesc = {};
        rasterDesc.FillMode = D3D11_FILL_WIREFRAME;
        rasterDesc.CullMode = D3D11_CULL_NONE;
        rasterDesc.FrontCounterClockwise = FALSE;
        rasterDesc.DepthClipEnable = TRUE;
        rasterDesc.ScissorEnable = FALSE;
        rasterDesc.MultisampleEnable = FALSE;
        rasterDesc.AntialiasedLineEnable = FALSE;
        ctx.Device->CreateRasterizerState(&rasterDesc, &m_RasterizerWireframeState);
    }

    ID3D11RasterizerState *target = enabled ? m_RasterizerWireframeState : m_RasterizerState;
    if (target)
    {
        ctx.DeviceContext->RSSetState(target);
        m_WireframeEnabled = enabled;
    }
}

bool DirectX11RendererAPI::LoadLoader(void *(* /*loadProc*/)(const char *))
{
    return true; // D3D11 is statically linked, no loader needed.
}

TEString DirectX11RendererAPI::GetVersionString() { return "Direct3D 11.0"; }
TEString DirectX11RendererAPI::GetGPUVendor() { return m_GPUDescription.empty() ? "Unknown" : m_GPUDescription; }
TEString DirectX11RendererAPI::GetGPURenderer()
{
    return m_GPUDescription.empty() ? "Direct3D 11 Hardware" : m_GPUDescription;
}

void DirectX11RendererAPI::GetViewport(int *viewport)
{
    if (!viewport)
        return;
    viewport[0] = m_ViewportX;
    viewport[1] = m_ViewportY;
    viewport[2] = static_cast<int>(m_ViewportW);
    viewport[3] = static_cast<int>(m_ViewportH);
}

void DirectX11RendererAPI::GetClearColor(float *color)
{
    if (!color)
        return;
    color[0] = m_ClearColor.x;
    color[1] = m_ClearColor.y;
    color[2] = m_ClearColor.z;
    color[3] = m_ClearColor.w;
}

void DirectX11RendererAPI::ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || !ctx.DeviceContext || !ctx.SwapChain)
        return;

    ID3D11Texture2D *backBuffer = nullptr;
    if (FAILED(ctx.SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&backBuffer))))
        return;

    D3D11_TEXTURE2D_DESC desc;
    backBuffer->GetDesc(&desc);

    D3D11_TEXTURE2D_DESC stagingDesc = desc;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.BindFlags = 0;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stagingDesc.MiscFlags = 0;

    ID3D11Texture2D *stagingTex = nullptr;
    if (FAILED(ctx.Device->CreateTexture2D(&stagingDesc, nullptr, &stagingTex)))
    {
        backBuffer->Release();
        return;
    }

    ctx.DeviceContext->CopyResource(stagingTex, backBuffer);
    backBuffer->Release();

    D3D11_MAPPED_SUBRESOURCE mapped;
    if (SUCCEEDED(ctx.DeviceContext->Map(stagingTex, 0, D3D11_MAP_READ, 0, &mapped)))
    {
        char *dst = reinterpret_cast<char *>(outPixels);
        const char *src = reinterpret_cast<const char *>(mapped.pData);
        uint32_t stride = mapped.RowPitch;
        // Standard top-down RGBA row order (row 0 = top of viewport)
        for (int row = 0; row < height; ++row)
        {
            int srcRow = y + row;
            if (srcRow < 0 || srcRow >= static_cast<int>(desc.Height))
                continue;
            memcpy(dst + row * width * 4, src + srcRow * stride + x * 4, width * 4);
        }
        ctx.DeviceContext->Unmap(stagingTex, 0);
    }
    stagingTex->Release();
}

void DirectX11RendererAPI::SetBlendFunc(BlendFactor src, BlendFactor dst)
{
    DX11Context &ctx = DX11Context::Get();
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = ToDXBlend(src);
    blendDesc.RenderTarget[0].DestBlend = ToDXBlend(dst);
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ID3D11BlendState *bs = nullptr;
    ctx.Device->CreateBlendState(&blendDesc, &bs);
    ctx.DeviceContext->OMSetBlendState(bs, nullptr, 0xFFFFFFFF);
    bs->Release();
}

void DirectX11RendererAPI::SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                                BlendFactor dstAlpha)
{
    DX11Context &ctx = DX11Context::Get();
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = ToDXBlend(srcRGB);
    blendDesc.RenderTarget[0].DestBlend = ToDXBlend(dstRGB);
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = ToDXBlend(srcAlpha);
    blendDesc.RenderTarget[0].DestBlendAlpha = ToDXBlend(dstAlpha);
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ID3D11BlendState *bs = nullptr;
    ctx.Device->CreateBlendState(&blendDesc, &bs);
    ctx.DeviceContext->OMSetBlendState(bs, nullptr, 0xFFFFFFFF);
    bs->Release();
}

void DirectX11RendererAPI::EnsureGpuQueriesInitialized()
{
    if (m_GpuQueriesInitialized)
        return;

    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || !ctx.DeviceContext)
        return;

    m_GpuQueriesInitialized = true;

    D3D11_QUERY_DESC disjointDesc = {};
    disjointDesc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;

    D3D11_QUERY_DESC tsDesc = {};
    tsDesc.Query = D3D11_QUERY_TIMESTAMP;

    bool allOk = true;
    for (uint32 f = 0; f < kGpuFrameRingSize; ++f)
    {
        DX11GpuFrameQueries &slot = m_GpuFrames[f];
        if (FAILED(ctx.Device->CreateQuery(&disjointDesc, &slot.DisjointQuery)) ||
            FAILED(ctx.Device->CreateQuery(&tsDesc, &slot.FrameStartQuery)) ||
            FAILED(ctx.Device->CreateQuery(&tsDesc, &slot.FrameEndQuery)))
        {
            allOk = false;
            break;
        }
        slot.ScopeStartQueries.Resize(kMaxGpuScopesPerFrame);
        slot.ScopeEndQueries.Resize(kMaxGpuScopesPerFrame);
        for (uint32 s = 0; s < kMaxGpuScopesPerFrame; ++s)
        {
            slot.ScopeStartQueries[s] = nullptr;
            slot.ScopeEndQueries[s] = nullptr;
            if (FAILED(ctx.Device->CreateQuery(&tsDesc, &slot.ScopeStartQueries[s])) ||
                FAILED(ctx.Device->CreateQuery(&tsDesc, &slot.ScopeEndQueries[s])))
            {
                allOk = false;
                break;
            }
        }
        if (!allOk)
            break;
        slot.Submitted = false;
    }

    if (!allOk)
    {
        ShutdownGpuQueries();
        m_GpuQueriesInitialized = true;
        m_GpuTimestampsSupported = false;
        Instrumentor::Get().SetGpuProfilingAvailable(false);
        return;
    }

    m_GpuTimestampsSupported = true;
    Instrumentor::Get().SetGpuProfilingAvailable(true);
}

void DirectX11RendererAPI::ShutdownGpuQueries()
{
    for (uint32 f = 0; f < kGpuFrameRingSize; ++f)
    {
        DX11GpuFrameQueries &slot = m_GpuFrames[f];
        if (slot.DisjointQuery)
        {
            slot.DisjointQuery->Release();
            slot.DisjointQuery = nullptr;
        }
        if (slot.FrameStartQuery)
        {
            slot.FrameStartQuery->Release();
            slot.FrameStartQuery = nullptr;
        }
        if (slot.FrameEndQuery)
        {
            slot.FrameEndQuery->Release();
            slot.FrameEndQuery = nullptr;
        }
        for (size_t s = 0; s < slot.ScopeStartQueries.Num(); ++s)
        {
            if (slot.ScopeStartQueries[s])
                slot.ScopeStartQueries[s]->Release();
        }
        for (size_t s = 0; s < slot.ScopeEndQueries.Num(); ++s)
        {
            if (slot.ScopeEndQueries[s])
                slot.ScopeEndQueries[s]->Release();
        }
        slot.ScopeStartQueries.Clear();
        slot.ScopeEndQueries.Clear();
        slot.ActiveScopes.Clear();
        slot.Submitted = false;
    }
    m_GpuQueriesInitialized = false;
    m_GpuTimestampsSupported = false;
    m_GpuFrameActive = false;
    m_OpenScopeStack.Clear();
}

bool DirectX11RendererAPI::SupportsGpuTimestamps() const
{
    if (m_GpuQueriesInitialized)
        return m_GpuTimestampsSupported;
    DX11Context &ctx = DX11Context::Get();
    return ctx.Device != nullptr && ctx.DeviceContext != nullptr;
}

void DirectX11RendererAPI::BeginGpuProfileFrame()
{
    EnsureGpuQueriesInitialized();
    DX11Context &ctx = DX11Context::Get();
    if (!m_GpuTimestampsSupported || !ctx.DeviceContext)
        return;

    // Resolve oldest frame slot (2 frames behind) without stalling
    uint32 readSlot = (m_CurrentGpuSlot + 1) % kGpuFrameRingSize;
    DX11GpuFrameQueries &readFrame = m_GpuFrames[readSlot];
    if (readFrame.Submitted)
    {
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjointData = {};
        HRESULT hr = ctx.DeviceContext->GetData(readFrame.DisjointQuery, &disjointData, sizeof(disjointData),
                                                D3D11_ASYNC_GETDATA_DONOTFLUSH);
        if (hr == S_OK)
        {
            if (!disjointData.Disjoint && disjointData.Frequency > 0)
            {
                UINT64 frameStart = 0;
                UINT64 frameEnd = 0;
                if (ctx.DeviceContext->GetData(readFrame.FrameStartQuery, &frameStart, sizeof(frameStart),
                                               D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
                    ctx.DeviceContext->GetData(readFrame.FrameEndQuery, &frameEnd, sizeof(frameEnd),
                                               D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
                    frameEnd >= frameStart)
                {
                    float64 freq = TECast<float64>(disjointData.Frequency);
                    float32 frameGpuMs = TECast<float32>(TECast<float64>(frameEnd - frameStart) * 1000.0 / freq);
                    Instrumentor::Get().RecordGpuFrameTime(frameGpuMs);

                    for (size_t i = 0; i < readFrame.ActiveScopes.Num(); ++i)
                    {
                        const DX11GpuScopeRecord &rec = readFrame.ActiveScopes[i];
                        if (!rec.Ended)
                            continue;
                        UINT64 sTick = 0;
                        UINT64 eTick = 0;
                        if (ctx.DeviceContext->GetData(rec.StartQuery, &sTick, sizeof(sTick),
                                                       D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
                            ctx.DeviceContext->GetData(rec.EndQuery, &eTick, sizeof(eTick),
                                                       D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
                            eTick >= sTick)
                        {
                            float32 durMs = TECast<float32>(TECast<float64>(eTick - sTick) * 1000.0 / freq);
                            int64 relStartUs =
                                (sTick >= frameStart)
                                    ? TECast<int64>(TECast<float64>(sTick - frameStart) * 1000000.0 / freq)
                                    : 0;
                            Instrumentor::Get().RecordGpuScope(rec.Name, durMs, relStartUs, rec.Depth);
                        }
                    }
                }
            }
            readFrame.Submitted = false;
            readFrame.ActiveScopes.Clear();
        }
    }

    DX11GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    cur.ActiveScopes.Clear();
    cur.Submitted = false;
    m_OpenScopeStack.Clear();
    m_CurrentGpuDepth = 0;
    m_GpuFrameActive = true;

    ctx.DeviceContext->Begin(cur.DisjointQuery);
    ctx.DeviceContext->End(cur.FrameStartQuery);
}

void DirectX11RendererAPI::EndGpuProfileFrame()
{
    DX11Context &ctx = DX11Context::Get();
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive || !ctx.DeviceContext)
        return;

    DX11GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    ctx.DeviceContext->End(cur.FrameEndQuery);
    ctx.DeviceContext->End(cur.DisjointQuery);
    cur.Submitted = true;
    m_GpuFrameActive = false;
    m_OpenScopeStack.Clear();
    m_CurrentGpuDepth = 0;
    m_CurrentGpuSlot = (m_CurrentGpuSlot + 1) % kGpuFrameRingSize;
}

void DirectX11RendererAPI::BeginGpuProfileScope(const char *name)
{
    DX11Context &ctx = DX11Context::Get();
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive || !ctx.DeviceContext || !name)
        return;

    DX11GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    if (cur.ActiveScopes.Num() >= kMaxGpuScopesPerFrame)
        return;

    uint32 idx = TECast<uint32>(cur.ActiveScopes.Num());
    DX11GpuScopeRecord rec;
    rec.Name = name;
    rec.StartQuery = cur.ScopeStartQueries[idx];
    rec.EndQuery = cur.ScopeEndQueries[idx];
    rec.Depth = m_CurrentGpuDepth++;
    rec.Ended = false;
    cur.ActiveScopes.Add(rec);
    m_OpenScopeStack.Add(idx);

    ctx.DeviceContext->End(rec.StartQuery);
}

void DirectX11RendererAPI::EndGpuProfileScope()
{
    DX11Context &ctx = DX11Context::Get();
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive || !ctx.DeviceContext || m_OpenScopeStack.IsEmpty())
        return;

    uint32 idx = m_OpenScopeStack[m_OpenScopeStack.Num() - 1];
    m_OpenScopeStack.RemoveAt(m_OpenScopeStack.Num() - 1);
    if (m_CurrentGpuDepth > 0)
        m_CurrentGpuDepth--;

    DX11GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    if (idx < cur.ActiveScopes.Num())
    {
        cur.ActiveScopes[idx].Ended = true;
        ctx.DeviceContext->End(cur.ActiveScopes[idx].EndQuery);
    }
}

bool DirectX11RendererAPI::CreateSecondarySwapChain(uint32_t surfaceId, void *nativeWindowHandle, uint32_t width,
                                                    uint32_t height)
{
    if (surfaceId == 0u || !nativeWindowHandle || width == 0u || height == 0u)
        return false;

    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || !ctx.DeviceContext)
        return false;

    if (m_SecondarySurfaces.Find(surfaceId) != nullptr)
        DestroySecondarySwapChain(surfaceId);

    IDXGIDevice *dxgiDevice = nullptr;
    IDXGIAdapter *dxgiAdapter = nullptr;
    IDXGIFactory *dxgiFactory = nullptr;
    if (FAILED(ctx.Device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxgiDevice))) ||
        !dxgiDevice)
        return false;
    if (FAILED(dxgiDevice->GetAdapter(&dxgiAdapter)) || !dxgiAdapter)
    {
        dxgiDevice->Release();
        return false;
    }
    if (FAILED(dxgiAdapter->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void **>(&dxgiFactory))) || !dxgiFactory)
    {
        dxgiAdapter->Release();
        dxgiDevice->Release();
        return false;
    }

    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = width;
    scd.BufferDesc.Height = height;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 0;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = static_cast<HWND>(nativeWindowHandle);
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Flags = (m_UsingFlipModel && m_AllowTearing) ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;

    IDXGISwapChain *swapChain = nullptr;
    const HRESULT hr = dxgiFactory->CreateSwapChain(ctx.Device, &scd, &swapChain);
    if (SUCCEEDED(hr) && swapChain)
        dxgiFactory->MakeWindowAssociation(static_cast<HWND>(nativeWindowHandle), DXGI_MWA_NO_ALT_ENTER);

    dxgiFactory->Release();
    dxgiAdapter->Release();
    dxgiDevice->Release();

    if (FAILED(hr) || !swapChain)
    {
        TE_CORE_ERROR("[DirectX11] CreateSecondarySwapChain failed for surface {0} (hr=0x{1})", surfaceId,
                      TEString::ToHex(static_cast<uint32_t>(hr)).c_str());
        return false;
    }

    ID3D11Texture2D *backBuffer = nullptr;
    ID3D11RenderTargetView *rtv = nullptr;
    if (SUCCEEDED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&backBuffer))) &&
        backBuffer)
    {
        ctx.Device->CreateRenderTargetView(backBuffer, nullptr, &rtv);
        backBuffer->Release();
    }

    if (!rtv)
    {
        swapChain->Release();
        return false;
    }

    DX11SecondarySurface surf;
    surf.SwapChain = swapChain;
    surf.RenderTargetView = rtv;
    surf.Width = width;
    surf.Height = height;
    m_SecondarySurfaces[surfaceId] = surf;
    return true;
}

void DirectX11RendererAPI::ResizeSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height)
{
    if (width == 0u || height == 0u)
        return;

    DX11SecondarySurface *surf = m_SecondarySurfaces.Find(surfaceId);
    DX11Context &ctx = DX11Context::Get();
    if (!surf || !surf->SwapChain || !ctx.Device || !ctx.DeviceContext)
        return;
    if (surf->Width == width && surf->Height == height)
        return;

    ctx.DeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
    if (surf->RenderTargetView)
    {
        surf->RenderTargetView->Release();
        surf->RenderTargetView = nullptr;
    }

    const UINT flags = (m_UsingFlipModel && m_AllowTearing) ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;
    const HRESULT hr = surf->SwapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, flags);
    if (SUCCEEDED(hr))
    {
        ID3D11Texture2D *backBuffer = nullptr;
        if (SUCCEEDED(
                surf->SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&backBuffer))) &&
            backBuffer)
        {
            ctx.Device->CreateRenderTargetView(backBuffer, nullptr, &surf->RenderTargetView);
            backBuffer->Release();
        }
        surf->Width = width;
        surf->Height = height;
    }

    if (ctx.RenderTargetView)
        ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
}

bool DirectX11RendererAPI::BeginSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height,
                                                   const TEVector4 &clearColor)
{
    if (width == 0u || height == 0u)
        return false;

    DX11SecondarySurface *surf = m_SecondarySurfaces.Find(surfaceId);
    DX11Context &ctx = DX11Context::Get();
    if (!surf || !surf->SwapChain || !ctx.DeviceContext)
        return false;

    if (surf->Width != width || surf->Height != height)
        ResizeSecondarySwapChain(surfaceId, width, height);

    if (!surf->RenderTargetView)
        return false;

    ctx.DeviceContext->OMSetRenderTargets(1, &surf->RenderTargetView, nullptr);
    D3D11_VIEWPORT vp = {};
    vp.TopLeftX = 0.0f;
    vp.TopLeftY = 0.0f;
    vp.Width = static_cast<float>(width);
    vp.Height = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ctx.DeviceContext->RSSetViewports(1, &vp);

    const float col[4] = {clearColor.x, clearColor.y, clearColor.z, clearColor.w};
    ctx.DeviceContext->ClearRenderTargetView(surf->RenderTargetView, col);
    return true;
}

void DirectX11RendererAPI::EndSecondarySwapChain(uint32_t /*surfaceId*/)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    if (ctx.RenderTargetView)
        ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
    if (m_ViewportW > 0u && m_ViewportH > 0u)
    {
        D3D11_VIEWPORT vp = {};
        vp.TopLeftX = static_cast<float>(m_ViewportX);
        vp.TopLeftY = static_cast<float>(m_ViewportY);
        vp.Width = static_cast<float>(m_ViewportW);
        vp.Height = static_cast<float>(m_ViewportH);
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        ctx.DeviceContext->RSSetViewports(1, &vp);
    }
}

void DirectX11RendererAPI::PresentSecondarySwapChain(uint32_t surfaceId)
{
    DX11SecondarySurface *surf = m_SecondarySurfaces.Find(surfaceId);
    if (!surf || !surf->SwapChain)
        return;
    const UINT flags = (m_UsingFlipModel && m_AllowTearing) ? DXGI_PRESENT_ALLOW_TEARING : 0u;
    surf->SwapChain->Present(0u, flags);
}

void DirectX11RendererAPI::DestroySecondarySwapChain(uint32_t surfaceId)
{
    DX11SecondarySurface *surf = m_SecondarySurfaces.Find(surfaceId);
    if (!surf)
        return;

    DX11Context &ctx = DX11Context::Get();
    if (ctx.DeviceContext)
    {
        ctx.DeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
        ctx.DeviceContext->Flush();
    }

    ID3D11RenderTargetView *rtv = surf->RenderTargetView;
    IDXGISwapChain *sc = surf->SwapChain;
    m_SecondarySurfaces.Remove(surfaceId);

    // Release synchronously on RenderThread BEFORE the host OS window (HWND) is destroyed
    // so DXGI flip-model composition surfaces never outlive their HWND.
    if (rtv)
        rtv->Release();
    if (sc)
        sc->Release();

    if (ctx.DeviceContext && ctx.RenderTargetView)
        ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
}

void DirectX11RendererAPI::DestroyAllSecondarySwapChains()
{
    TEArray<uint32_t> ids;
    for (const auto &kv : m_SecondarySurfaces)
        ids.Add(kv.first);
    for (size_t i = 0; i < ids.Num(); ++i)
        DestroySecondarySwapChain(ids[i]);
}

#endif // TE_SUPPORT_DIRECTX11 && TE_PLATFORM_WINDOWS
