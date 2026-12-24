#include "PreRequisites.h"
#include "ImGuiDX11Backend.hpp"
#include "Log.h"
#include <d3d11.h>
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "imgui.h"
#include "backends/imgui_impl_dx11.h"

bool ImGuiDX11Backend::Init(void *nativeWindow)
{
    (void)nativeWindow;
    if (m_Initialized)
        return true;

    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || !ctx.DeviceContext)
    {
        TE_CORE_ERROR("[DX11 UI] DirectX11 device not ready for ImGui render backend init.");
        return false;
    }

    if (!ImGui_ImplDX11_Init(ctx.Device, ctx.DeviceContext))
    {
        TE_CORE_ERROR("[DX11 UI] ImGui_ImplDX11_Init failed.");
        return false;
    }

    if (!ImGui_ImplDX11_CreateDeviceObjects())
    {
        TE_CORE_ERROR("[DX11 UI] ImGui_ImplDX11_CreateDeviceObjects failed.");
        return false;
    }

    m_Initialized = true;
    TE_CORE_INFO("[DX11 UI] DirectX11 render backend initialized.");
    return true;
}

void ImGuiDX11Backend::Shutdown()
{
    if (m_Initialized)
    {
        ImGui_ImplDX11_Shutdown();
        m_Initialized = false;
    }
}

void ImGuiDX11Backend::PrepareFrame()
{
    if (m_Initialized)
    {
        ImGui_ImplDX11_NewFrame();
    }
}

void ImGuiDX11Backend::RenderDrawData(void *drawData)
{
    if (drawData && m_Initialized)
    {
        DX11Context &ctx = DX11Context::Get();
        if (ctx.DeviceContext && ctx.RenderTargetView)
        {
            ctx.DeviceContext->OMSetRenderTargets(1, &ctx.RenderTargetView, ctx.DepthStencilView);
        }
        ImGui_ImplDX11_RenderDrawData(static_cast<ImDrawData *>(drawData));
    }
}
