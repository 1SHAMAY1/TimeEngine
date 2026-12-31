#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLRendererAPI.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "IWindow.hpp"
#include "RendererContext.hpp"
#include "Time/Instrumentor.hpp"
#include <glad/glad.h>

// NOTE: RendererAPI::GetAPI() and RendererAPI::Create() are defined in
// DirectX11RendererAPI.cpp so that all backends are visible in one place.

void OpenGLRendererAPI::Init()
{
    if (glad_glEnable && glad_glBlendFunc)
    {
        glEnable(GL_BLEND);
        if (glad_glBlendFuncSeparate)
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    if (glad_glDepthFunc)
        glDepthFunc(GL_LEQUAL);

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
        if (glad_glBlendFuncSeparate)
            glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else
            glBlendFunc(GL_ONE, GL_ONE);
        glDisable(GL_DEPTH_TEST);
    }
    else if (blendMode == 2) // Multiplicative
    {
        if (glad_glBlendFuncSeparate)
            glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else
            glBlendFunc(GL_DST_COLOR, GL_ZERO);
        glDisable(GL_DEPTH_TEST);
    }
    else // Normal
    {
        if (glad_glBlendFuncSeparate)
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_DEPTH_TEST);
        if (glad_glDepthFunc)
            glDepthFunc(GL_LEQUAL);
    }
}

void OpenGLRendererAPI::SetWireframe(bool enabled)
{
    if (m_WireframeEnabled == enabled || !glad_glPolygonMode)
        return;
    glPolygonMode(GL_FRONT_AND_BACK, enabled ? GL_LINE : GL_FILL);
    m_WireframeEnabled = enabled;
}

void OpenGLRendererAPI::Present()
{
    if (void *nativeWindow = RendererContext::GetNativeWindow())
        IWindow::SwapBuffers(nativeWindow);
}

float OpenGLRendererAPI::GetRefreshIntervalMs() const
{
    return IWindow::GetMonitorRefreshIntervalMs(RendererContext::GetNativeWindow());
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

OpenGLRendererAPI::~OpenGLRendererAPI()
{
    ShutdownGpuQueries();
    RHIDeferredDestroyQueue::FlushAll();
}

void OpenGLRendererAPI::EnsureGpuQueriesInitialized()
{
    if (m_GpuQueriesInitialized)
        return;
    m_GpuQueriesInitialized = true;

    if (!glad_glGenQueries || !glad_glDeleteQueries || !glad_glQueryCounter || !glad_glGetQueryObjectiv ||
        !glad_glGetQueryObjectui64v)
    {
        m_GpuTimestampsSupported = false;
        Instrumentor::Get().SetGpuProfilingAvailable(false);
        return;
    }

    for (uint32 f = 0; f < kGpuFrameRingSize; ++f)
    {
        GpuFrameQueries &slot = m_GpuFrames[f];
        glGenQueries(1, &slot.FrameStartQuery);
        glGenQueries(1, &slot.FrameEndQuery);
        slot.ScopeStartQueries.Resize(kMaxGpuScopesPerFrame);
        slot.ScopeEndQueries.Resize(kMaxGpuScopesPerFrame);
        glGenQueries(TECast<GLsizei>(kMaxGpuScopesPerFrame), slot.ScopeStartQueries.Data());
        glGenQueries(TECast<GLsizei>(kMaxGpuScopesPerFrame), slot.ScopeEndQueries.Data());
        slot.Submitted = false;
    }

    m_GpuTimestampsSupported = (m_GpuFrames[0].FrameStartQuery != 0 && m_GpuFrames[0].FrameEndQuery != 0);
    Instrumentor::Get().SetGpuProfilingAvailable(m_GpuTimestampsSupported);
}

void OpenGLRendererAPI::ShutdownGpuQueries()
{
    if (!m_GpuQueriesInitialized)
        return;

    if (glad_glDeleteQueries)
    {
        for (uint32 f = 0; f < kGpuFrameRingSize; ++f)
        {
            GpuFrameQueries &slot = m_GpuFrames[f];
            if (slot.FrameStartQuery != 0)
            {
                glDeleteQueries(1, &slot.FrameStartQuery);
                slot.FrameStartQuery = 0;
            }
            if (slot.FrameEndQuery != 0)
            {
                glDeleteQueries(1, &slot.FrameEndQuery);
                slot.FrameEndQuery = 0;
            }
            if (!slot.ScopeStartQueries.IsEmpty())
            {
                glDeleteQueries(TECast<GLsizei>(slot.ScopeStartQueries.Num()), slot.ScopeStartQueries.Data());
                slot.ScopeStartQueries.Clear();
            }
            if (!slot.ScopeEndQueries.IsEmpty())
            {
                glDeleteQueries(TECast<GLsizei>(slot.ScopeEndQueries.Num()), slot.ScopeEndQueries.Data());
                slot.ScopeEndQueries.Clear();
            }
            slot.ActiveScopes.Clear();
            slot.Submitted = false;
        }
    }
    m_GpuQueriesInitialized = false;
    m_GpuTimestampsSupported = false;
    m_GpuFrameActive = false;
}

bool OpenGLRendererAPI::SupportsGpuTimestamps() const
{
    if (m_GpuQueriesInitialized)
        return m_GpuTimestampsSupported;
    return glad_glGenQueries && glad_glQueryCounter && glad_glGetQueryObjectiv && glad_glGetQueryObjectui64v;
}

void OpenGLRendererAPI::BeginGpuProfileFrame()
{
    EnsureGpuQueriesInitialized();
    if (!m_GpuTimestampsSupported)
        return;

    // Resolve oldest slot (2 frames behind) without blocking the GPU pipeline
    uint32 readSlot = (m_CurrentGpuSlot + 1) % kGpuFrameRingSize;
    GpuFrameQueries &readFrame = m_GpuFrames[readSlot];
    if (readFrame.Submitted)
    {
        GLint available = 0;
        glGetQueryObjectiv(readFrame.FrameEndQuery, GL_QUERY_RESULT_AVAILABLE, &available);
        if (available)
        {
            GLuint64 frameStartNs = 0;
            GLuint64 frameEndNs = 0;
            glGetQueryObjectui64v(readFrame.FrameStartQuery, GL_QUERY_RESULT, &frameStartNs);
            glGetQueryObjectui64v(readFrame.FrameEndQuery, GL_QUERY_RESULT, &frameEndNs);
            if (frameEndNs >= frameStartNs)
            {
                float32 frameGpuMs = TECast<float32>(frameEndNs - frameStartNs) / 1000000.0f;
                Instrumentor::Get().RecordGpuFrameTime(frameGpuMs);
            }

            for (size_t i = 0; i < readFrame.ActiveScopes.Num(); ++i)
            {
                const GpuScopeRecord &rec = readFrame.ActiveScopes[i];
                if (!rec.Ended)
                    continue;
                GLint scopeAvail = 0;
                glGetQueryObjectiv(rec.EndQuery, GL_QUERY_RESULT_AVAILABLE, &scopeAvail);
                if (!scopeAvail)
                    continue;
                GLuint64 sNs = 0;
                GLuint64 eNs = 0;
                glGetQueryObjectui64v(rec.StartQuery, GL_QUERY_RESULT, &sNs);
                glGetQueryObjectui64v(rec.EndQuery, GL_QUERY_RESULT, &eNs);
                if (eNs >= sNs)
                {
                    float32 durMs = TECast<float32>(eNs - sNs) / 1000000.0f;
                    int64 relStartUs = (sNs >= frameStartNs) ? TECast<int64>((sNs - frameStartNs) / 1000) : 0;
                    Instrumentor::Get().RecordGpuScope(rec.Name, durMs, relStartUs, rec.Depth);
                }
            }
            readFrame.Submitted = false;
            readFrame.ActiveScopes.Clear();
        }
    }

    GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    cur.ActiveScopes.Clear();
    cur.Submitted = false;
    m_OpenScopeStack.Clear();
    m_CurrentGpuDepth = 0;
    m_GpuFrameActive = true;

    glQueryCounter(cur.FrameStartQuery, GL_TIMESTAMP);
}

void OpenGLRendererAPI::EndGpuProfileFrame()
{
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive)
        return;

    GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    glQueryCounter(cur.FrameEndQuery, GL_TIMESTAMP);
    cur.Submitted = true;
    m_GpuFrameActive = false;
    m_OpenScopeStack.Clear();
    m_CurrentGpuDepth = 0;
    m_CurrentGpuSlot = (m_CurrentGpuSlot + 1) % kGpuFrameRingSize;
}

void OpenGLRendererAPI::BeginGpuProfileScope(const char *name)
{
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive || !name)
        return;

    GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    if (cur.ActiveScopes.Num() >= kMaxGpuScopesPerFrame)
        return;

    uint32 idx = TECast<uint32>(cur.ActiveScopes.Num());
    GpuScopeRecord rec;
    rec.Name = name;
    rec.StartQuery = cur.ScopeStartQueries[idx];
    rec.EndQuery = cur.ScopeEndQueries[idx];
    rec.Depth = m_CurrentGpuDepth++;
    rec.Ended = false;
    cur.ActiveScopes.Add(rec);
    m_OpenScopeStack.Add(idx);

    glQueryCounter(rec.StartQuery, GL_TIMESTAMP);
}

void OpenGLRendererAPI::EndGpuProfileScope()
{
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive || m_OpenScopeStack.IsEmpty())
        return;

    uint32 idx = m_OpenScopeStack[m_OpenScopeStack.Num() - 1];
    m_OpenScopeStack.RemoveAt(m_OpenScopeStack.Num() - 1);
    if (m_CurrentGpuDepth > 0)
        m_CurrentGpuDepth--;

    GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    if (idx < cur.ActiveScopes.Num())
    {
        cur.ActiveScopes[idx].Ended = true;
        glQueryCounter(cur.ActiveScopes[idx].EndQuery, GL_TIMESTAMP);
    }
}

bool OpenGLRendererAPI::CreateSecondarySwapChain(uint32_t /*surfaceId*/, void * /*nativeWindowHandle*/,
                                                 uint32_t /*width*/, uint32_t /*height*/)
{
    return true;
}

bool OpenGLRendererAPI::BeginSecondarySwapChain(uint32_t /*surfaceId*/, uint32_t width, uint32_t height,
                                                const TEVector4 &clearColor)
{
    if (width == 0u || height == 0u)
        return false;
    if (glad_glBindFramebuffer)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (glad_glViewport)
        glViewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
    if (glad_glClearColor)
        glClearColor(clearColor.x, clearColor.y, clearColor.z, clearColor.w);
    if (glad_glClear)
        glClear(GL_COLOR_BUFFER_BIT);
    return true;
}

void OpenGLRendererAPI::EndSecondarySwapChain(uint32_t /*surfaceId*/)
{
    if (glad_glBindFramebuffer)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
