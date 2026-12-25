#pragma once

#include "Plugin/IPlugin.hpp"
#include "GameplayUtils.hpp"

#ifdef TE_PLATFORM_WINDOWS
#include <Windows.h>
#ifdef GetClassName
#undef GetClassName
#endif
#endif

enum class EPluginState : uint8
{
    Shipping = 0,
    Experimental = 1
};

struct PluginInfo
{
    TEString Name;
    TEString DisplayName;                            // Optional friendly UI title (falls back to Name)
    TEString Version;
    TEString EngineVersion;                          // Optional compatible engine version
    TEString Author = "TimeEngine Team";
    TEString Description;
    EPluginState State = EPluginState::Experimental; // Shipping | Experimental
    TEString Category = "Engine";                    // "Engine" | "Project"
    TEString SubCategory = "General";                // Configurable: "Editor", "Gameplay", "Audio", "Rendering", etc.
    TEString DocsURL;                                // Optional documentation URL or local path
    TEString SupportURL;                             // Optional support URL
    TEString MarketplaceURL;                         // Optional marketplace URL
    TEString Type = "Native"; // "Native" (.dll/.so), "Script" (.teasset scripts + schemas), or "Content" (.teasset)
    TEString EntryScript;     // Optional relative path (e.g. "Scripts/plugin_main.teasset")
    TEArray<TEString> Dependencies;                  // Optional comma-separated plugin dependencies
    TEArray<TEString> Tags;                          // Optional searchable keywords
    bool IsBetaVersion = false;
    bool CanContainContent = false;
    bool Enabled = false;     // Controlled solely by active .teproj EnabledPlugins
    TEString Path;            // Path to the .teplugin file
    TEString LibraryPath;     // Path to the compiled .dll/.so/.dylib (if Native)
    TEString ResourcesDir;    // Path to the plugin's Resources directory (Icons/UI) if present on disk
};

struct PluginProgressMessage
{
    TEString PluginName;
    size_t LoadedCount = 0;
    size_t TotalCount = 0;
    bool IsComplete = false;
};

class TE_API PluginManager
{
public:
    static void Initialize();
    static void Shutdown();

    static void LoadPlugin(const TEString &pluginDescriptorPath);
    static void LoadAllDiscoveredPlugins();
    static bool StepLoadNextPlugin(TEString &outCurrentPluginName, size_t &outLoadedCount, size_t &outTotalCount);
    static void StartAsyncLoading();
    static void CancelAsyncLoading();
    static bool TryGetAsyncProgress(PluginProgressMessage &outMsg);
    static bool IsAsyncLoadingComplete();
    static bool IsFullyLoaded();
    static float GetLoadProgress();

    static void UnloadPlugin(const TEString &name);
    static bool ReloadNativePlugin(const TEString &name);
    static bool CreateShadowLibraryCopy(const TEString &sourceLibPath, const TEString &moduleName,
                                        TEString &outShadowLibPath, TEString *outShadowPdbPath = nullptr);
    static void SetPluginEnabled(const TEString &name, bool enabled);
    static void SyncWithProject(TERef<class Project> project);

    static TERef<IPlugin> GetPluginInstance(const TEString &name);
    static const TEArray<PluginInfo> &GetLoadedPlugins();
    static const TEArray<PluginInfo> &GetDiscoveredPlugins();

    static void DiscoverPlugins();
    static bool ParsePluginDescriptor(const TEString &path, PluginInfo &outInfo);
    static void AddCustomSearchDirectory(const TEString &dir);
    static bool IsPluginLoaded(const TEString &name);
    static bool IsPluginEnabled(const TEString &name);
    static bool HasPendingRestart();
    static bool CreateUserPlugin(const TEString &pluginsRootDir, const TEString &name, const TEString &author,
                                 const TEString &description, const TEString &pluginType, bool includeSampleComponent,
                                 TEString &outDescriptorPath);

private:
    struct LoadedPluginInstance
    {
        PluginInfo Info;
#ifdef TE_PLATFORM_WINDOWS
        HMODULE Module = nullptr;
#else
        void *Module = nullptr;
#endif
        TEString ShadowLibraryPath;
        TEString ShadowPdbPath;
        TERef<IPlugin> Instance = nullptr;
    };

    static TEArray<PluginInfo> s_DiscoveredPlugins;
    static TEArray<LoadedPluginInstance> s_LoadedPluginInstances;
    static TEArray<PluginInfo> s_LoadedPlugins; // For public inspection
    static size_t s_NextLoadIndex;
    static bool s_FullyLoaded;
    static bool s_PendingRestart;
};
