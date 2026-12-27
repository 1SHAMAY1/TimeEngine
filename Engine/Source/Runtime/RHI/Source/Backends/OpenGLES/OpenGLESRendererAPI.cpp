#include "PreRequisites.h"
#include "Renderer/OpenGLES/OpenGLESRendererAPI.hpp"
#include "RendererContext.hpp"
#include <GLES3/gl3.h>
#include "Log.h"

// NOTE: RendererAPI::GetAPI() and RendererAPI::Create() are defined in
// DirectX11RendererAPI.cpp so that all backends are visible in one place.

// ---------------------------------------------------------------------------
// OpenGLESRendererAPI implementation
// ---------------------------------------------------------------------------

static GLenum GetGLESBlendFactor(BlendFactor factor)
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

void OpenGLESRendererAPI::Init()
{
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    TE_CORE_INFO("[OpenGL ES] Initialized OpenGLESRendererAPI");
}

bool OpenGLESRendererAPI::InitHeadless()
{
    const GLubyte *version = glGetString(GL_VERSION);
    if (!version)
        return false;
    Init();
    return true;
}

void OpenGLESRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    glViewport(static_cast<GLint>(x), static_cast<GLint>(y), static_cast<GLsizei>(width), static_cast<GLsizei>(height));
}

void OpenGLESRendererAPI::SetClearColor(const TEVector4 &color) { glClearColor(color.x, color.y, color.z, color.w); }

void OpenGLESRendererAPI::Clear() { glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); }

void OpenGLESRendererAPI::DrawIndexed(uint32_t vao, uint32_t indexCount)
{
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT, nullptr);
}

void OpenGLESRendererAPI::DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                               uint32_t firstIndex, int32_t /*vertexOffset*/, uint32_t /*firstInstance*/)
{
    if (instanceCount == 0 || indexCount == 0)
        return;

    glBindVertexArray(vao);
    const void *indexOffsetPtr = reinterpret_cast<const void *>(static_cast<uintptr_t>(firstIndex) * sizeof(uint32_t));
    glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT, indexOffsetPtr,
                            static_cast<GLsizei>(instanceCount));
}

void OpenGLESRendererAPI::DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                              uint32_t firstVertex, uint32_t /*firstInstance*/)
{
    if (instanceCount == 0 || vertexCount == 0)
        return;

    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(firstVertex), static_cast<GLsizei>(vertexCount),
                          static_cast<GLsizei>(instanceCount));
}

void OpenGLESRendererAPI::SetBlendMode(int blendMode)
{
    glEnable(GL_BLEND);
    if (blendMode == 1) // Additive
    {
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);
    }
    else if (blendMode == 2) // Multiplicative
    {
        glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);
    }
    else // Normal alpha
    {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_DEPTH_TEST);
    }
}

bool OpenGLESRendererAPI::LoadLoader(void *(*loadProc)(const char *))
{
    (void)loadProc;
    const char *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
    if (!version)
        return false;
    const char *vendor = reinterpret_cast<const char *>(glGetString(GL_VENDOR));
    if (vendor)
        m_Vendor = vendor;
    const char *renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    if (renderer)
        m_Renderer = renderer;
    m_Version = version;
    return true;
}

TEString OpenGLESRendererAPI::GetVersionString()
{
    if (!m_Version.IsEmpty())
        return m_Version;
    const char *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
    if (version)
        m_Version = version;
    return m_Version.IsEmpty() ? "Unknown" : m_Version;
}

TEString OpenGLESRendererAPI::GetGPUVendor()
{
    if (!m_Vendor.IsEmpty())
        return m_Vendor;
    const char *vendor = reinterpret_cast<const char *>(glGetString(GL_VENDOR));
    if (vendor)
        m_Vendor = vendor;
    return m_Vendor.IsEmpty() ? "Unknown" : m_Vendor;
}

TEString OpenGLESRendererAPI::GetGPURenderer()
{
    if (!m_Renderer.IsEmpty())
        return m_Renderer;
    const char *renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    if (renderer)
        m_Renderer = renderer;
    return m_Renderer.IsEmpty() ? "Unknown" : m_Renderer;
}

void OpenGLESRendererAPI::GetViewport(int *viewport) { glGetIntegerv(GL_VIEWPORT, viewport); }

void OpenGLESRendererAPI::GetClearColor(float *color) { glGetFloatv(GL_COLOR_CLEAR_VALUE, color); }

void OpenGLESRendererAPI::ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels)
{
    if (!outPixels || width <= 0 || height <= 0)
        return;

    glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, outPixels);

    // Flip OpenGLES bottom-up rows to standard top-down RGBA order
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

void OpenGLESRendererAPI::SetBlendFunc(BlendFactor src, BlendFactor dst)
{
    glBlendFunc(GetGLESBlendFactor(src), GetGLESBlendFactor(dst));
}

void OpenGLESRendererAPI::SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                               BlendFactor dstAlpha)
{
    glBlendFuncSeparate(GetGLESBlendFactor(srcRGB), GetGLESBlendFactor(dstRGB), GetGLESBlendFactor(srcAlpha),
                        GetGLESBlendFactor(dstAlpha));
}
