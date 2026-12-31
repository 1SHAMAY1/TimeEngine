#pragma once
#include "PreRequisites.h"
#include "GraphicsAPI.hpp"

class TE_API RendererContext
{
public:
    static void SetAPI(GraphicsAPI api);
    static GraphicsAPI GetAPI();
    static void SetNativeWindow(void *window);
    static void *GetNativeWindow();
    static bool IsAPISupported(GraphicsAPI api);
    static GraphicsAPI GetDefaultSupportedAPI();
    static TEString APIToString(GraphicsAPI api);
    static GraphicsAPI StringToAPI(const TEString &str);

    // GPU selection and detection
    static void EnableBestGPU(); // Call before context creation
    static TEString GetGPUVendor();
    static TEString GetGPURenderer();
    static TEString GetGPUType(); // "Dedicated", "Integrated", or "Unknown"
private:
    static GraphicsAPI s_API;
    static void *s_NativeWindow;
};
