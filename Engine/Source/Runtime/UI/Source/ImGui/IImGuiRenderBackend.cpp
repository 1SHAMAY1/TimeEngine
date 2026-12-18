#include "PreRequisites.h"
#include "IImGuiRenderBackend.hpp"
#include "RendererContext.hpp"
#include "Log.h"

#ifdef TE_SUPPORT_DIRECTX11
#include "ImGuiDX11Backend.hpp"
#endif

#ifdef TE_SUPPORT_OPENGL
#include "ImGuiOpenGLBackend.hpp"
#endif

#ifdef TE_SUPPORT_OPENGLES
#include "ImGuiOpenGLESBackend.hpp"
#endif

#ifdef TE_SUPPORT_VULKAN
#include "ImGuiVulkanBackend.hpp"
#endif

#ifdef TE_SUPPORT_METAL
#include "ImGuiMetalBackend.hpp"
#endif

TEScope<IImGuiRenderBackend> IImGuiRenderBackend::Create(GraphicsAPI api)
{
    switch (api)
    {
#ifdef TE_SUPPORT_DIRECTX11
    case GraphicsAPI::DirectX11:
        return CreateScope<ImGuiDX11Backend>();
#endif

#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return CreateScope<ImGuiOpenGLBackend>();
#endif

#ifdef TE_SUPPORT_OPENGLES
    case GraphicsAPI::OpenGLES:
        return CreateScope<ImGuiOpenGLESBackend>();
#endif

#ifdef TE_SUPPORT_VULKAN
    case GraphicsAPI::Vulkan:
        return CreateScope<ImGuiVulkanBackend>();
#endif

#ifdef TE_SUPPORT_METAL
    case GraphicsAPI::Metal:
        return CreateScope<ImGuiMetalBackend>();
#endif

    default:
        TE_CORE_ERROR("IImGuiRenderBackend::Create: Graphics API is not supported in this build.");
        return nullptr;
    }
}
