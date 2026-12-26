#pragma once

#include "PreRequisites.h"
#include "Plugin/TEPluginHostAPI.h"

#ifdef TE_PLATFORM_WINDOWS
#define TE_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#else
#define TE_PLUGIN_EXPORT extern "C"
#endif

// Header-only typed C++ wrapper over TEPluginHostAPI for native plugins.
class TEPluginHost
{
public:
    static void Bind(const TEPluginHostAPI *host) { s_Host = host; }
    static void Unbind() { s_Host = nullptr; }
    [[nodiscard]] static const TEPluginHostAPI *Get() { return s_Host; }
    [[nodiscard]] static bool IsBound() { return s_Host != nullptr; }

    static void LogInfo(const TEString &msg)
    {
        if (s_Host && s_Host->Log)
            s_Host->Log(TE_LOG_INFO, msg.c_str());
    }

    static void LogWarn(const TEString &msg)
    {
        if (s_Host && s_Host->Log)
            s_Host->Log(TE_LOG_WARN, msg.c_str());
    }

    static void LogError(const TEString &msg)
    {
        if (s_Host && s_Host->Log)
            s_Host->Log(TE_LOG_ERROR, msg.c_str());
    }

    static uint32 InternComponentID(const TEString &stableName, uint64 nameHash)
    {
        if (s_Host && s_Host->InternComponentID)
            return s_Host->InternComponentID(stableName.c_str(), nameHash);
        return TECast<uint32>(-1);
    }

private:
    inline static const TEPluginHostAPI *s_Host = nullptr;
};

// Standard C-ABI plugin entrypoint macro (replaces legacy TE_REGISTER_PLUGIN / CreatePluginInstance).
#define TE_DEFINE_PLUGIN(PluginType)                                                                                   \
    static TERef<IPlugin> s_TEPluginSingleton_##PluginType;                                                            \
    TE_PLUGIN_EXPORT int TE_PluginInit(const TEPluginHostAPI *host, uint32_t apiVersion)                               \
    {                                                                                                                  \
        if (!host || apiVersion != TE_PLUGIN_API_VERSION || host->ApiVersion != TE_PLUGIN_API_VERSION ||               \
            host->StructSize < sizeof(TEPluginHostAPI))                                                                \
            return 0;                                                                                                  \
        TEPluginHost::Bind(host);                                                                                      \
        s_TEPluginSingleton_##PluginType = CreateRef<PluginType>();                                                    \
        if (!s_TEPluginSingleton_##PluginType)                                                                         \
            return 0;                                                                                                  \
        return 1;                                                                                                      \
    }                                                                                                                  \
    TE_PLUGIN_EXPORT void TE_PluginShutdown(void)                                                                      \
    {                                                                                                                  \
        if (s_TEPluginSingleton_##PluginType)                                                                          \
        {                                                                                                              \
            s_TEPluginSingleton_##PluginType->OnUnload();                                                              \
            s_TEPluginSingleton_##PluginType.reset();                                                                  \
        }                                                                                                              \
        TEPluginHost::Unbind();                                                                                        \
    }                                                                                                                  \
    TE_PLUGIN_EXPORT void *TE_PluginGetInstance(void)                                                                  \
    {                                                                                                                  \
        return &s_TEPluginSingleton_##PluginType;                                                                      \
    }
