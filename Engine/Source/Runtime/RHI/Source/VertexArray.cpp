#include "PreRequisites.h"
#include "VertexArray.hpp"
#include "GraphicsAPI.hpp"
#ifdef TE_SUPPORT_OPENGL
#include "Renderer/OpenGL/OpenGLVertexArray.hpp"
#endif
#include "RendererContext.hpp"
#if defined(TE_SUPPORT_OPENGLES)
#include "Renderer/OpenGLES/OpenGLESVertexArray.hpp"
#endif
#ifdef TE_SUPPORT_DIRECTX11
#include "Renderer/DirectX11/DirectX11VertexArray.hpp"
#endif
#ifdef TE_SUPPORT_VULKAN
#include "Renderer/Vulkan/VulkanVertexArray.hpp"
#endif
#ifdef TE_SUPPORT_METAL
#include "Renderer/Metal/MetalVertexArray.hpp"
#endif

TERef<VertexArray> VertexArray::Create()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return CreateRef<OpenGLVertexArray>();
#endif
#if defined(TE_SUPPORT_OPENGLES)
    case GraphicsAPI::OpenGLES:
        return CreateRef<OpenGLESVertexArray>();
#else
    case GraphicsAPI::OpenGLES:
        return nullptr;
#endif
#ifdef TE_SUPPORT_VULKAN
    case GraphicsAPI::Vulkan:
        return CreateRef<VulkanVertexArray>();
#endif
#ifdef TE_SUPPORT_DIRECTX11
    case GraphicsAPI::DirectX11:
        return CreateRef<DirectX11VertexArray>();
#endif
#ifdef TE_SUPPORT_METAL
    case GraphicsAPI::Metal:
        return CreateRef<MetalVertexArray>();
#endif
    default:
        return nullptr;
    }
}
