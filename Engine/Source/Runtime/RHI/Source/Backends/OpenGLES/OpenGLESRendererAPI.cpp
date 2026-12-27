#include "PreRequisites.h"
#include "Renderer/OpenGLES/OpenGLESRendererAPI.hpp"
#include "RendererContext.hpp"
#include "Time/Instrumentor.hpp"
#include <GLES3/gl3.h>
#include "Log.h"

#ifndef GL_TIMESTAMP_EXT
#define GL_TIMESTAMP_EXT 0x8E28
#endif
#ifndef GL_QUERY_RESULT_EXT
#define GL_QUERY_RESULT_EXT 0x8866
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE_EXT
#define GL_QUERY_RESULT_AVAILABLE_EXT 0x8867
#endif
#ifndef GL_GPU_DISJOINT_EXT
#define GL_GPU_DISJOINT_EXT 0x8FBB
#endif

// NOTE: RendererAPI::GetAPI() and RendererAPI::Create() are defined in
// DirectX11RendererAPI.cpp so that all backends are visible in one place.

// ---------------------------------------------------------------------------
// OpenGLESRendererAPI implementation
// ---------------------------------------------------------------------------

OpenGLESRendererAPI::~OpenGLESRendererAPI()
{
    ShutdownGpuQueries();
}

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
    if (loadProc)
    {
        m_glGenQueriesEXT = reinterpret_cast<PFNGLGENQUERIESEXTPROC>(loadProc("glGenQueriesEXT"));
        m_glDeleteQueriesEXT = reinterpret_cast<PFNGLDELETEQUERIESEXTPROC>(loadProc("glDeleteQueriesEXT"));
        m_glQueryCounterEXT = reinterpret_cast<PFNGLQUERYCOUNTEREXTPROC>(loadProc("glQueryCounterEXT"));
        m_glGetQueryObjectivEXT = reinterpret_cast<PFNGLGETQUERYOBJECTIVEXTPROC>(loadProc("glGetQueryObjectivEXT"));
        m_glGetQueryObjectui64vEXT =
            reinterpret_cast<PFNGLGETQUERYOBJECTUI64VEXTPROC>(loadProc("glGetQueryObjectui64vEXT"));
    }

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

// ---------------------------------------------------------------------------
// OpenGL ES 3.0 GPU Hardware Timestamp Queries (EXT_disjoint_timer_query)
// ---------------------------------------------------------------------------

void OpenGLESRendererAPI::EnsureGpuQueriesInitialized()
{
    if (m_GpuQueriesInitialized)
        return;

    m_GpuQueriesInitialized = true;

    bool hasFuncs = m_glGenQueriesEXT && m_glDeleteQueriesEXT && m_glQueryCounterEXT && m_glGetQueryObjectivEXT &&
                    m_glGetQueryObjectui64vEXT;

    bool hasExtension = false;
    GLint numExtensions = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &numExtensions);
    for (GLint i = 0; i < numExtensions; ++i)
    {
        const char *ext = reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(i)));
        if (ext && TEStringView(ext) == TEStringView("GL_EXT_disjoint_timer_query"))
        {
            hasExtension = true;
            break;
        }
    }

    if (!hasFuncs || !hasExtension)
    {
        m_GpuTimestampsSupported = false;
        Instrumentor::Get().SetGpuProfilingAvailable(false);
        return;
    }

    for (uint32 s = 0; s < kGpuFrameRingSize; ++s)
    {
        GpuFrameQueries &slot = m_GpuFrames[s];
        uint32 frameIds[2] = {};
        m_glGenQueriesEXT(2, frameIds);
        slot.FrameStartQuery = frameIds[0];
        slot.FrameEndQuery = frameIds[1];
        m_glGenQueriesEXT(TECast<int>(kMaxGpuScopesPerFrame), slot.ScopeStartQueries);
        m_glGenQueriesEXT(TECast<int>(kMaxGpuScopesPerFrame), slot.ScopeEndQueries);
        slot.ActiveScopes.Reserve(kMaxGpuScopesPerFrame);
        slot.Submitted = false;
    }

    m_GpuTimestampsSupported = true;
    Instrumentor::Get().SetGpuProfilingAvailable(true);
    TE_CORE_INFO("[OpenGL ES] GPU hardware timestamp queries enabled (GL_EXT_disjoint_timer_query).");
}

void OpenGLESRendererAPI::ShutdownGpuQueries()
{
    if (!m_GpuQueriesInitialized)
        return;

    if (m_glDeleteQueriesEXT)
    {
        for (uint32 s = 0; s < kGpuFrameRingSize; ++s)
        {
            GpuFrameQueries &slot = m_GpuFrames[s];
            uint32 frameIds[2] = {slot.FrameStartQuery, slot.FrameEndQuery};
            if (frameIds[0] || frameIds[1])
                m_glDeleteQueriesEXT(2, frameIds);
            m_glDeleteQueriesEXT(TECast<int>(kMaxGpuScopesPerFrame), slot.ScopeStartQueries);
            m_glDeleteQueriesEXT(TECast<int>(kMaxGpuScopesPerFrame), slot.ScopeEndQueries);
            slot.FrameStartQuery = 0;
            slot.FrameEndQuery = 0;
            slot.ActiveScopes.Clear();
            slot.Submitted = false;
        }
    }
    m_GpuQueriesInitialized = false;
    m_GpuTimestampsSupported = false;
    m_GpuFrameActive = false;
}

bool OpenGLESRendererAPI::SupportsGpuTimestamps() const
{
    if (m_GpuQueriesInitialized)
        return m_GpuTimestampsSupported;
    return m_glGenQueriesEXT && m_glQueryCounterEXT && m_glGetQueryObjectivEXT && m_glGetQueryObjectui64vEXT;
}

void OpenGLESRendererAPI::BeginGpuProfileFrame()
{
    EnsureGpuQueriesInitialized();
    if (!m_GpuTimestampsSupported)
        return;

    // Resolve oldest slot (2 frames behind) without blocking the GPU pipeline
    uint32 readSlot = (m_CurrentGpuSlot + 1) % kGpuFrameRingSize;
    GpuFrameQueries &readFrame = m_GpuFrames[readSlot];
    if (readFrame.Submitted)
    {
        GLint disjoint = 0;
        glGetIntegerv(GL_GPU_DISJOINT_EXT, &disjoint);

        GLint available = 0;
        m_glGetQueryObjectivEXT(readFrame.FrameEndQuery, GL_QUERY_RESULT_AVAILABLE_EXT, &available);
        if (available)
        {
            if (!disjoint)
            {
                uint64 frameStartNs = 0;
                uint64 frameEndNs = 0;
                m_glGetQueryObjectui64vEXT(readFrame.FrameStartQuery, GL_QUERY_RESULT_EXT, &frameStartNs);
                m_glGetQueryObjectui64vEXT(readFrame.FrameEndQuery, GL_QUERY_RESULT_EXT, &frameEndNs);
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
                    m_glGetQueryObjectivEXT(rec.EndQuery, GL_QUERY_RESULT_AVAILABLE_EXT, &scopeAvail);
                    if (!scopeAvail)
                        continue;
                    uint64 sNs = 0;
                    uint64 eNs = 0;
                    m_glGetQueryObjectui64vEXT(rec.StartQuery, GL_QUERY_RESULT_EXT, &sNs);
                    m_glGetQueryObjectui64vEXT(rec.EndQuery, GL_QUERY_RESULT_EXT, &eNs);
                    if (eNs >= sNs)
                    {
                        float32 durMs = TECast<float32>(eNs - sNs) / 1000000.0f;
                        int64 relStartUs = (sNs >= frameStartNs) ? TECast<int64>((sNs - frameStartNs) / 1000) : 0;
                        Instrumentor::Get().RecordGpuScope(rec.Name, durMs, relStartUs, rec.Depth);
                    }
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

    m_glQueryCounterEXT(cur.FrameStartQuery, GL_TIMESTAMP_EXT);
}

void OpenGLESRendererAPI::EndGpuProfileFrame()
{
    if (!m_GpuTimestampsSupported || !m_GpuFrameActive)
        return;

    GpuFrameQueries &cur = m_GpuFrames[m_CurrentGpuSlot];
    m_glQueryCounterEXT(cur.FrameEndQuery, GL_TIMESTAMP_EXT);
    cur.Submitted = true;
    m_GpuFrameActive = false;
    m_OpenScopeStack.Clear();
    m_CurrentGpuDepth = 0;
    m_CurrentGpuSlot = (m_CurrentGpuSlot + 1) % kGpuFrameRingSize;
}

void OpenGLESRendererAPI::BeginGpuProfileScope(const char *name)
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

    m_glQueryCounterEXT(rec.StartQuery, GL_TIMESTAMP_EXT);
}

void OpenGLESRendererAPI::EndGpuProfileScope()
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
        m_glQueryCounterEXT(cur.ActiveScopes[idx].EndQuery, GL_TIMESTAMP_EXT);
    }
}
