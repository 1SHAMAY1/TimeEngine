#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLRendererAPI.hpp"
#include "RendererContext.hpp"
#include <glad/glad.h>

// NOTE: RendererAPI::GetAPI() and RendererAPI::Create() are defined in
// DirectX11RendererAPI.cpp so that all backends are visible in one place.

void OpenGLRendererAPI::Init()
{
    if (glad_glEnable && glad_glBlendFunc)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    if (m_Vendor.IsEmpty() && glad_glGetString)
    {
        const char *vendor = (const char *)glGetString(GL_VENDOR);
        if (vendor)
            m_Vendor = vendor;
    }
    if (m_Renderer.IsEmpty() && glad_glGetString)
    {
        const char *renderer = (const char *)glGetString(GL_RENDERER);
        if (renderer)
            m_Renderer = renderer;
    }
    if (m_Version.IsEmpty() && glad_glGetString)
    {
        const char *version = (const char *)glGetString(GL_VERSION);
        if (version)
            m_Version = version;
    }
}

bool OpenGLRendererAPI::InitHeadless()
{
    if (!glad_glGetString)
        return false;
    Init();
    return true;
}

void OpenGLRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    if (glad_glViewport)
        glViewport(x, y, width, height);
}

void OpenGLRendererAPI::SetClearColor(const TEVector4 &color)
{
    if (glad_glClearColor)
        glClearColor(color.x, color.y, color.z, color.w);
}

void OpenGLRendererAPI::Clear()
{
    if (glad_glClear)
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void OpenGLRendererAPI::DrawIndexed(uint32_t vao, uint32_t indexCount)
{
    if (glad_glBindVertexArray && glad_glDrawElements)
    {
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    }
}

void OpenGLRendererAPI::DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                             uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
{
    if (!glad_glBindVertexArray || instanceCount == 0 || indexCount == 0)
        return;

    glBindVertexArray(vao);
    const void *indexOffsetPtr = reinterpret_cast<const void *>(static_cast<uintptr_t>(firstIndex) * sizeof(uint32_t));
    if (firstInstance != 0 || vertexOffset != 0)
    {
        if (glad_glDrawElementsInstancedBaseVertexBaseInstance)
        {
            glDrawElementsInstancedBaseVertexBaseInstance(GL_TRIANGLES, static_cast<GLsizei>(indexCount),
                                                          GL_UNSIGNED_INT, indexOffsetPtr,
                                                          static_cast<GLsizei>(instanceCount),
                                                          static_cast<GLint>(vertexOffset), firstInstance);
            return;
        }
    }
    if (glad_glDrawElementsInstanced)
    {
        glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT, indexOffsetPtr,
                                static_cast<GLsizei>(instanceCount));
    }
}

void OpenGLRendererAPI::DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                            uint32_t firstVertex, uint32_t firstInstance)
{
    if (!glad_glBindVertexArray || instanceCount == 0 || vertexCount == 0)
        return;

    glBindVertexArray(vao);
    if (firstInstance != 0 && glad_glDrawArraysInstancedBaseInstance)
    {
        glDrawArraysInstancedBaseInstance(GL_TRIANGLES, static_cast<GLint>(firstVertex),
                                          static_cast<GLsizei>(vertexCount), static_cast<GLsizei>(instanceCount),
                                          firstInstance);
    }
    else if (glad_glDrawArraysInstanced)
    {
        glDrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(firstVertex), static_cast<GLsizei>(vertexCount),
                              static_cast<GLsizei>(instanceCount));
    }
}

void OpenGLRendererAPI::SetBlendMode(int blendMode)
{
    if (!glad_glEnable || !glad_glBlendFunc || !glad_glDisable)
        return;

    glEnable(GL_BLEND);
    if (blendMode == 1) // Additive
    {
        glBlendFunc(GL_ONE, GL_ONE);
        glDisable(GL_DEPTH_TEST);
    }
    else if (blendMode == 2) // Multiplicative
    {
        glBlendFunc(GL_DST_COLOR, GL_ZERO);
        glDisable(GL_DEPTH_TEST);
    }
    else // Normal
    {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_DEPTH_TEST);
    }
}

bool OpenGLRendererAPI::LoadLoader(void *(*loadProc)(const char *))
{
    bool success = gladLoadGLLoader((GLADloadproc)loadProc);
    if (success)
    {
        const char *vendor = (const char *)glGetString(GL_VENDOR);
        if (vendor)
            m_Vendor = vendor;
        const char *renderer = (const char *)glGetString(GL_RENDERER);
        if (renderer)
            m_Renderer = renderer;
        const char *version = (const char *)glGetString(GL_VERSION);
        if (version)
            m_Version = version;
    }
    return success;
}

TEString OpenGLRendererAPI::GetVersionString()
{
    if (!m_Version.IsEmpty())
        return m_Version;
    const char *version = (const char *)glGetString(GL_VERSION);
    if (version)
        m_Version = version;
    return m_Version.IsEmpty() ? "Unknown" : m_Version;
}

TEString OpenGLRendererAPI::GetGPUVendor()
{
    if (!m_Vendor.IsEmpty())
        return m_Vendor;
    const char *vendor = (const char *)glGetString(GL_VENDOR);
    if (vendor)
        m_Vendor = vendor;
    return m_Vendor.IsEmpty() ? "Unknown" : m_Vendor;
}

TEString OpenGLRendererAPI::GetGPURenderer()
{
    if (!m_Renderer.IsEmpty())
        return m_Renderer;
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    if (renderer)
        m_Renderer = renderer;
    return m_Renderer.IsEmpty() ? "Unknown" : m_Renderer;
}

static GLenum GetGLBlendFactor(BlendFactor factor)
{
    switch (factor)
    {
    case BlendFactor::Zero:
        return GL_ZERO;
    case BlendFactor::One:
        return GL_ONE;
    case BlendFactor::SrcAlpha:
        return GL_SRC_ALPHA;
    case BlendFactor::OneMinusSrcAlpha:
        return GL_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::DstColor:
        return GL_DST_COLOR;
    }
    return GL_ONE;
}

void OpenGLRendererAPI::GetViewport(int *viewport) { glGetIntegerv(GL_VIEWPORT, viewport); }

void OpenGLRendererAPI::GetClearColor(float *color) { glGetFloatv(GL_COLOR_CLEAR_VALUE, color); }

void OpenGLRendererAPI::ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels)
{
    if (!outPixels || width <= 0 || height <= 0)
        return;

    glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, outPixels);

    // Flip OpenGL bottom-up rows to standard top-down RGBA order
    const size_t rowBytes = static_cast<size_t>(width) * 4u;
    TEArray<uint8> tmpRow;
    tmpRow.Resize(rowBytes);
    uint8 *bytes = TECast<uint8 *>(outPixels);
    for (int row = 0; row < height / 2; ++row)
    {
        const size_t topOff = static_cast<size_t>(row) * rowBytes;
        const size_t botOff = static_cast<size_t>(height - 1 - row) * rowBytes;
        memcpy(tmpRow.Data(), bytes + topOff, rowBytes);
        memcpy(bytes + topOff, bytes + botOff, rowBytes);
        memcpy(bytes + botOff, tmpRow.Data(), rowBytes);
    }
}

void OpenGLRendererAPI::SetBlendFunc(BlendFactor src, BlendFactor dst)
{
    glBlendFunc(GetGLBlendFactor(src), GetGLBlendFactor(dst));
}

void OpenGLRendererAPI::SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                             BlendFactor dstAlpha)
{
    glBlendFuncSeparate(GetGLBlendFactor(srcRGB), GetGLBlendFactor(dstRGB), GetGLBlendFactor(srcAlpha),
                        GetGLBlendFactor(dstAlpha));
}
