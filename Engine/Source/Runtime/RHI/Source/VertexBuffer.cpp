#include "PreRequisites.h"
#include "VertexBuffer.hpp"
#include "GraphicsAPI.hpp"
#ifdef TE_SUPPORT_OPENGL
#include "Renderer/OpenGL/OpenGLVertexBuffer.hpp"
#endif
#include "RendererContext.hpp"
#if defined(TE_SUPPORT_OPENGLES)
#include "Renderer/OpenGLES/OpenGLESVertexBuffer.hpp"
#endif
#ifdef TE_SUPPORT_DIRECTX11
#include "Renderer/DirectX11/DirectX11VertexBuffer.hpp"
#endif
#ifdef TE_SUPPORT_VULKAN
#include "Renderer/Vulkan/VulkanVertexBuffer.hpp"
#endif
#ifdef TE_SUPPORT_METAL
#include "Renderer/Metal/MetalVertexBuffer.hpp"
#endif

TERef<VertexBuffer> VertexBuffer::Create(uint32_t size)
{
    switch (RendererContext::GetAPI())
    {
    case GraphicsAPI::None:
        return nullptr;
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return CreateRef<OpenGLVertexBuffer>(size);
#endif
#if defined(TE_SUPPORT_OPENGLES)
    case GraphicsAPI::OpenGLES:
        return CreateRef<OpenGLESVertexBuffer>(nullptr, size);
#else
    case GraphicsAPI::OpenGLES:
        return nullptr;
#endif
#ifdef TE_SUPPORT_VULKAN
    case GraphicsAPI::Vulkan:
        return CreateRef<VulkanVertexBuffer>(nullptr, size);
#endif
#ifdef TE_SUPPORT_DIRECTX11
    case GraphicsAPI::DirectX11:
        return CreateRef<DirectX11VertexBuffer>(nullptr, size);
#endif
#ifdef TE_SUPPORT_METAL
    case GraphicsAPI::Metal:
        return CreateRef<MetalVertexBuffer>(nullptr, size);
#endif
    default:
        return nullptr;
    }
}

TERef<VertexBuffer> VertexBuffer::Create(float *vertices, uint32_t size)
{
    switch (RendererContext::GetAPI())
    {
    case GraphicsAPI::None:
        return nullptr;
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return CreateRef<OpenGLVertexBuffer>(vertices, size);
#endif
#if defined(TE_SUPPORT_OPENGLES)
    case GraphicsAPI::OpenGLES:
        return CreateRef<OpenGLESVertexBuffer>(vertices, size);
#else
    case GraphicsAPI::OpenGLES:
        return nullptr;
#endif
#ifdef TE_SUPPORT_VULKAN
    case GraphicsAPI::Vulkan:
        return CreateRef<VulkanVertexBuffer>(vertices, size);
#endif
#ifdef TE_SUPPORT_DIRECTX11
    case GraphicsAPI::DirectX11:
        return CreateRef<DirectX11VertexBuffer>(vertices, size);
#endif
#ifdef TE_SUPPORT_METAL
    case GraphicsAPI::Metal:
        return CreateRef<MetalVertexBuffer>(vertices, size);
#endif
    default:
        return nullptr;
    }
}
