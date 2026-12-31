#pragma once
#include "PreRequisites.h"
#include "RendererAPI.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "MathUtils.hpp"

class TE_API RenderCommand
{
public:
    static void Init()
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->Init();
    }

    static bool InitHeadless()
    {
        EnsureAPI();
        return s_RendererAPI ? s_RendererAPI->InitHeadless() : false;
    }

    static void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetViewport(x, y, width, height);
    }

    static void SetClearColor(const TEVector4 &color)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetClearColor(color);
    }

    static void Clear()
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->Clear();
    }

    static void DrawIndexed(uint32_t vao, uint32_t indexCount)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->DrawIndexed(vao, indexCount);
    }

    static void DrawIndexedInstanced(uint32_t vao, uint32_t indexCount, uint32_t instanceCount,
                                     uint32_t firstIndex = 0, int32_t vertexOffset = 0, uint32_t firstInstance = 0)
    {
        EnsureAPI();
        if (s_RendererAPI && instanceCount > 0 && indexCount > 0)
            s_RendererAPI->DrawIndexedInstanced(vao, indexCount, instanceCount, firstIndex, vertexOffset,
                                                firstInstance);
    }

    static void DrawArraysInstanced(uint32_t vao, uint32_t vertexCount, uint32_t instanceCount,
                                    uint32_t firstVertex = 0, uint32_t firstInstance = 0)
    {
        EnsureAPI();
        if (s_RendererAPI && instanceCount > 0 && vertexCount > 0)
            s_RendererAPI->DrawArraysInstanced(vao, vertexCount, instanceCount, firstVertex, firstInstance);
    }

    static void SetBlendMode(int blendMode)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetBlendMode(blendMode);
    }

    static void SetWireframe(bool enabled)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetWireframe(enabled);
    }

    static void Present()
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->Present();
        RHIDeferredDestroyQueue::Drain();
    }

    static bool CreateSecondarySwapChain(uint32_t surfaceId, void *nativeWindowHandle, uint32_t width, uint32_t height)
    {
        EnsureAPI();
        return s_RendererAPI ? s_RendererAPI->CreateSecondarySwapChain(surfaceId, nativeWindowHandle, width, height)
                             : false;
    }

    static void ResizeSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->ResizeSecondarySwapChain(surfaceId, width, height);
    }

    static bool BeginSecondarySwapChain(uint32_t surfaceId, uint32_t width, uint32_t height,
                                        const TEVector4 &clearColor)
    {
        EnsureAPI();
        return s_RendererAPI ? s_RendererAPI->BeginSecondarySwapChain(surfaceId, width, height, clearColor) : false;
    }

    static void EndSecondarySwapChain(uint32_t surfaceId)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->EndSecondarySwapChain(surfaceId);
    }

    static void PresentSecondarySwapChain(uint32_t surfaceId)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->PresentSecondarySwapChain(surfaceId);
    }

    static void DestroySecondarySwapChain(uint32_t surfaceId)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->DestroySecondarySwapChain(surfaceId);
    }

    static void DestroyAllSecondarySwapChains()
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->DestroyAllSecondarySwapChains();
    }

    static bool SupportsNativeHalfVSync()
    {
        return s_RendererAPI ? s_RendererAPI->SupportsNativeHalfVSync() : false;
    }

    static float GetRefreshIntervalMs()
    {
        return s_RendererAPI ? s_RendererAPI->GetRefreshIntervalMs() : 16.6667f;
    }

    static float GetLastPresentWaitMs()
    {
        return s_RendererAPI ? s_RendererAPI->GetLastPresentWaitMs() : 0.0f;
    }

    static bool LoadLoader(void *(*loadProc)(const char *));

    static TEString GetVersionString()
    {
        EnsureAPI();
        return s_RendererAPI ? s_RendererAPI->GetVersionString() : "Unknown Version";
    }

    static TEString GetGPUVendor()
    {
        EnsureAPI();
        return s_RendererAPI ? s_RendererAPI->GetGPUVendor() : "Unknown Vendor";
    }

    static TEString GetGPURenderer()
    {
        EnsureAPI();
        return s_RendererAPI ? s_RendererAPI->GetGPURenderer() : "Unknown Renderer";
    }

    static void GetViewport(int *viewport)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->GetViewport(viewport);
    }

    static void GetClearColor(float *color)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->GetClearColor(color);
    }

    static void ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->ReadPixelsRGBA(x, y, width, height, outPixels);
    }

    static void SetBlendFunc(BlendFactor src, BlendFactor dst)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetBlendFunc(src, dst);
    }

    static void SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha, BlendFactor dstAlpha)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetBlendFuncSeparate(srcRGB, dstRGB, srcAlpha, dstAlpha);
    }

    static bool SupportsGpuTimestamps()
    {
        return s_RendererAPI ? s_RendererAPI->SupportsGpuTimestamps() : false;
    }

    static void BeginGpuProfileFrame()
    {
        if (s_RendererAPI)
            s_RendererAPI->BeginGpuProfileFrame();
    }

    static void EndGpuProfileFrame()
    {
        if (s_RendererAPI)
            s_RendererAPI->EndGpuProfileFrame();
    }

    static void BeginGpuProfileScope(const char *name)
    {
        if (s_RendererAPI && name)
            s_RendererAPI->BeginGpuProfileScope(name);
    }

    static void EndGpuProfileScope()
    {
        if (s_RendererAPI)
            s_RendererAPI->EndGpuProfileScope();
    }

    static RendererAPI *GetAPIInstance()
    {
        EnsureAPI();
        return s_RendererAPI.get();
    }

    static void EnsureAPI()
    {
        if (!s_RendererAPI)
            RecreateAPI();
    }

    static void RecreateAPI();
    static void Shutdown();

private:
    inline static TEScope<RendererAPI> s_RendererAPI = nullptr;
};

class TE_API ScopedGpuProfile
{
public:
    explicit ScopedGpuProfile(const char *name) : m_Active(name != nullptr)
    {
        if (m_Active)
            RenderCommand::BeginGpuProfileScope(name);
    }

    ~ScopedGpuProfile()
    {
        if (m_Active)
            RenderCommand::EndGpuProfileScope();
    }

private:
    bool m_Active = false;
};

#ifndef TE_GPU_PROFILE_SCOPE
#if defined(TE_SHIPPING)
#define TE_GPU_PROFILE_SCOPE(name)
#else
#define TE_GPU_PROFILE_SCOPE(name) ScopedGpuProfile TE_CONCAT(teGpuProfileScope_, __LINE__)(name)
#endif
#endif
