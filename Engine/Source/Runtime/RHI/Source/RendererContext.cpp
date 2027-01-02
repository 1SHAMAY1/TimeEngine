#include "PreRequisites.h"
#include "RendererContext.hpp"
#include "RenderCommand.hpp"

#ifdef _WIN32
// For GPU selection exports
extern "C"
{
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

#if defined(TE_TARGET_API_OPENGL) || (!defined(TE_SUPPORT_DIRECTX11) && defined(TE_SUPPORT_OPENGL))
GraphicsAPI RendererContext::s_API = GraphicsAPI::OpenGL;
#elif defined(TE_TARGET_API_VULKAN) || (!defined(TE_SUPPORT_DIRECTX11) && defined(TE_SUPPORT_VULKAN))
GraphicsAPI RendererContext::s_API = GraphicsAPI::Vulkan;
#elif defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)
GraphicsAPI RendererContext::s_API = GraphicsAPI::DirectX11;
#elif defined(TE_SUPPORT_METAL)
GraphicsAPI RendererContext::s_API = GraphicsAPI::Metal;
#else
GraphicsAPI RendererContext::s_API = GraphicsAPI::OpenGL;
#endif
void *RendererContext::s_NativeWindow = nullptr;

bool RendererContext::IsAPISupported(GraphicsAPI api)
{
    switch (api)
    {
    case GraphicsAPI::DirectX11:
#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)
        return true;
#else
        return false;
#endif
    case GraphicsAPI::OpenGL:
#ifdef TE_SUPPORT_OPENGL
        return true;
#else
        return false;
#endif
    case GraphicsAPI::OpenGLES:
#ifdef TE_SUPPORT_OPENGLES
        return true;
#else
        return false;
#endif
    case GraphicsAPI::Vulkan:
#ifdef TE_SUPPORT_VULKAN
        return true;
#else
        return false;
#endif
    case GraphicsAPI::Metal:
#ifdef TE_SUPPORT_METAL
        return true;
#else
        return false;
#endif
    default:
        return false;
    }
}

GraphicsAPI RendererContext::GetDefaultSupportedAPI()
{
#if defined(TE_PLATFORM_MACOS)
    if (IsAPISupported(GraphicsAPI::Metal))
        return GraphicsAPI::Metal;
#elif defined(TE_PLATFORM_WINDOWS)
    if (IsAPISupported(GraphicsAPI::DirectX11))
        return GraphicsAPI::DirectX11;
    if (IsAPISupported(GraphicsAPI::Vulkan))
        return GraphicsAPI::Vulkan;
    if (IsAPISupported(GraphicsAPI::OpenGL))
        return GraphicsAPI::OpenGL;
    if (IsAPISupported(GraphicsAPI::OpenGLES))
        return GraphicsAPI::OpenGLES;
#else // Linux & others
    if (IsAPISupported(GraphicsAPI::Vulkan))
        return GraphicsAPI::Vulkan;
    if (IsAPISupported(GraphicsAPI::OpenGL))
        return GraphicsAPI::OpenGL;
    if (IsAPISupported(GraphicsAPI::OpenGLES))
        return GraphicsAPI::OpenGLES;
#endif
    return GraphicsAPI::None;
}

TEString RendererContext::APIToString(GraphicsAPI api)
{
    switch (api)
    {
    case GraphicsAPI::DirectX11:
        return "DirectX11";
    case GraphicsAPI::OpenGL:
        return "OpenGL";
    case GraphicsAPI::Vulkan:
        return "Vulkan";
    case GraphicsAPI::OpenGLES:
        return "OpenGLES";
    case GraphicsAPI::Metal:
        return "Metal";
    default:
        return "None";
    }
}

GraphicsAPI RendererContext::StringToAPI(const TEString &str)
{
    if (str == "DirectX11" || str == "dx11" || str == "DX11")
        return GraphicsAPI::DirectX11;
    if (str == "OpenGL" || str == "opengl" || str == "GL")
        return GraphicsAPI::OpenGL;
    if (str == "Vulkan" || str == "vulkan" || str == "VK")
        return GraphicsAPI::Vulkan;
    if (str == "OpenGLES" || str == "opengles" || str == "GLES")
        return GraphicsAPI::OpenGLES;
    if (str == "Metal" || str == "metal")
        return GraphicsAPI::Metal;
    return GraphicsAPI::None;
}

void RendererContext::SetAPI(GraphicsAPI api)
{
    if (api == GraphicsAPI::None)
        return;

    if (!IsAPISupported(api))
    {
        return;
    }

    if (s_API == api)
        return;

    s_API = api;
    RenderCommand::RecreateAPI();
}

GraphicsAPI RendererContext::GetAPI() { return s_API; }

void RendererContext::SetNativeWindow(void *window) { s_NativeWindow = window; }

void *RendererContext::GetNativeWindow() { return s_NativeWindow; }

void RendererContext::EnableBestGPU()
{
    // This function is a no-op except for the exports above (which are always present if this TU is linked)
    // Call before context creation for best effect
}

TEString RendererContext::GetGPUVendor() { return RenderCommand::GetGPUVendor(); }

TEString RendererContext::GetGPURenderer() { return RenderCommand::GetGPURenderer(); }

TEString RendererContext::GetGPUType()
{
    TEString vendor = GetGPUVendor();
    TEString renderer = GetGPURenderer();
    // Heuristic: NVIDIA/AMD = Dedicated, Intel = Integrated
    if (vendor.find("NVIDIA") != TEString::npos || renderer.find("NVIDIA") != TEString::npos)
        return "Dedicated";
    if (vendor.find("AMD") != TEString::npos || renderer.find("AMD") != TEString::npos)
        return "Dedicated";
    if (vendor.find("Intel") != TEString::npos || renderer.find("Intel") != TEString::npos)
        return "Integrated";
    return "Unknown";
}
