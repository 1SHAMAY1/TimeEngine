#pragma once
#include "PreRequisites.h"
#include "RendererAPI.hpp"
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

    static void SetBlendMode(int blendMode)
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->SetBlendMode(blendMode);
    }

    static void Present()
    {
        EnsureAPI();
        if (s_RendererAPI)
            s_RendererAPI->Present();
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

private:
    inline static TEScope<RendererAPI> s_RendererAPI = nullptr;
};
