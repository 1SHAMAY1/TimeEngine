#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "Plugin/PluginManager.hpp"
#include "Plugin/TEPluginHostAPI.h"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Plugin/GameplayMessageBus.hpp"
#include "ComponentRegistry.hpp"
#include "ECS/RenderWorld.hpp"
#include "DynamicSchemaComponent.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptParser.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "Threading/Threading.hpp"
#include "ShortcutManager.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "AssetManager.hpp"
#include "Settings/EngineSettingsRegistry.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "TestRegistry.hpp"
#include "Reflection/TEReflection.hpp"
#include "MathUtils.hpp"

#ifndef TE_PLATFORM_WINDOWS
#include <dlfcn.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#else
#include <limits.h>
#include <unistd.h>
#endif
#endif

static void TEHost_Log(int level, const char *message)
{
    if (!message)
        return;
    if (level == TE_LOG_ERROR)
        TE_CORE_ERROR(message);
    else if (level == TE_LOG_WARN)
        TE_CORE_WARN(message);
    else
        TE_CORE_INFO(message);
}

static TEComponentID_C TEHost_InternComponentID(const char *stableName, uint64_t nameHash)
{
    if (!stableName)
        return NullComponentID;
    return ComponentTypeRegistry::Get().Intern(TEStringView(stableName), nameHash);
}

static void TEHost_UnregisterPluginOwner(const char *pluginName)
{
    if (!pluginName || !pluginName[0])
        return;
    TEString name(pluginName);
    ComponentRegistry::Get().UnregisterPlugin(name);
    DynamicSchemaCompiler::Get().UnloadPluginSchemas(name);
    AssetTypeRegistry::Get().UnregisterByOwner(name);
    TEReflectionRegistry::Get().UnregisterByOwner(name);
}

static TEEntityID_C TEHost_CreateEntity(void *entityManager)
{
    if (!entityManager)
        return NullEntity;
    return reinterpret_cast<EntityManager *>(entityManager)->CreateEntity().GetID();
}

static void TEHost_DestroyEntity(void *entityManager, TEEntityID_C entity)
{
    if (!entityManager || entity == NullEntity)
        return;
    auto *em = reinterpret_cast<EntityManager *>(entityManager);
    em->DestroyEntity(Entity(entity, em));
}

static int TEHost_IsEntityValid(const void *entityManager, TEEntityID_C entity)
{
    if (!entityManager || entity == NullEntity)
        return 0;
    return reinterpret_cast<const EntityManager *>(entityManager)->IsValid(entity) ? 1 : 0;
}

static void *TEHost_GetComponentRaw(void *entityManager, TEEntityID_C entity, TEComponentID_C compID)
{
    if (!entityManager || entity == NullEntity)
        return nullptr;
    return reinterpret_cast<EntityManager *>(entityManager)->GetComponentRaw(entity, compID);
}

static void *TEHost_AddComponentRaw(void *entityManager, TEEntityID_C entity, TEComponentID_C compID)
{
    if (!entityManager || entity == NullEntity)
        return nullptr;
    return reinterpret_cast<EntityManager *>(entityManager)->AddComponentByID(entity, compID);
}

static void TEHost_RemoveComponentRaw(void *entityManager, TEEntityID_C entity, TEComponentID_C compID)
{
    if (!entityManager || entity == NullEntity)
        return;
    reinterpret_cast<EntityManager *>(entityManager)->RemoveComponentByID(entity, compID);
}

static int TEHost_RegisterSchemaFromString(const char *schemaText, const char *ownerPlugin)
{
    if (!schemaText)
        return 0;
    return DynamicSchemaCompiler::Get().RegisterSchemaFromString(TEString(schemaText),
                                                                 ownerPlugin ? TEString(ownerPlugin) : TEString(""))
               ? 1
               : 0;
}

static uint64_t TEHost_RegisterAssetType(const char *typeName, const char *ownerPlugin, TEComponentID_C dataComponentID)
{
    if (!typeName || !typeName[0])
        return NullAssetTypeID;
    AssetTypeDescriptor desc;
    desc.TypeName = TEString(typeName);
    desc.OwnerModule = (ownerPlugin && ownerPlugin[0]) ? TEString(ownerPlugin) : TEString("Plugin");
    desc.DataComponentID = dataComponentID;
    return AssetTypeRegistry::Get().RegisterType(desc);
}

static void TEHost_UnregisterAssetTypesByOwner(const char *ownerPlugin)
{
    if (!ownerPlugin || !ownerPlugin[0])
        return;
    AssetTypeRegistry::Get().UnregisterByOwner(TEString(ownerPlugin));
}

static void *TEHost_GetAssetDataRaw(TEAssetHandle_C handle, TEComponentID_C compID)
{
    return AssetWorld::Get().GetDataRaw(handle, compID);
}

static const char *TEHost_GetProjectDir(void)
{
    static TEString s_CachedDir;
    if (auto active = Project::GetActive())
    {
        s_CachedDir = active->GetProjectDirectory();
        return s_CachedDir.c_str();
    }
    return "";
}

static const TEPluginHostAPI &GetPluginHostAPI()
{
    static const TEPluginHostAPI s_HostAPI = {
        TE_PLUGIN_API_VERSION,
        sizeof(TEPluginHostAPI),
        "0.1.0",
        &TEHost_Log,
        &TEHost_InternComponentID,
        &TEHost_UnregisterPluginOwner,
        &TEHost_CreateEntity,
        &TEHost_DestroyEntity,
        &TEHost_IsEntityValid,
        &TEHost_GetComponentRaw,
        &TEHost_AddComponentRaw,
        &TEHost_RemoveComponentRaw,
        &TEHost_RegisterSchemaFromString,
        &TEHost_RegisterAssetType,
        &TEHost_UnregisterAssetTypesByOwner,
        &TEHost_GetAssetDataRaw,
        &TEHost_GetProjectDir,
    };
    return s_HostAPI;
}

static TEString GetSharedLibraryExtension()
{
#ifdef TE_PLATFORM_WINDOWS
    return ".dll";
#elif defined(__APPLE__)
    return ".dylib";
#else
    return ".so";
#endif
}

static TEString GetSharedLibraryName(const TEString &name)
{
#ifdef TE_PLATFORM_WINDOWS
    return name + ".dll";
#elif defined(__APPLE__)
    return TEString("lib") + name + ".dylib";
#else
    return TEString("lib") + name + ".so";
#endif
}

#ifdef TE_PLATFORM_WINDOWS
using DynamicLibHandle = HMODULE;
#else
using DynamicLibHandle = void *;
#endif

static DynamicLibHandle OpenDynamicLib(const TEString &path)
{
#ifdef TE_PLATFORM_WINDOWS
    return LoadLibraryA(path.c_str());
#else
    return dlopen(path.c_str(), RTLD_NOW);
#endif
}

static void *GetDynamicLibSymbol(DynamicLibHandle handle, const char *symbol)
{
    if (!handle || !symbol)
        return nullptr;
#ifdef TE_PLATFORM_WINDOWS
    return reinterpret_cast<void *>(GetProcAddress(handle, symbol));
#else
    return dlsym(handle, symbol);
#endif
}

static void CloseDynamicLib(DynamicLibHandle handle)
{
    if (!handle)
        return;
#ifdef TE_PLATFORM_WINDOWS
    FreeLibrary(handle);
#else
    dlclose(handle);
#endif
}

static TEString GetDynamicLibError()
{
#ifdef TE_PLATFORM_WINDOWS
    return TEString::FromUInt64(static_cast<uint64_t>(GetLastError()));
#else
    const char *err = dlerror();
    return err ? TEString(err) : TEString("unknown dlerror");
#endif
}

static void CleanupShadowCopy(const TEString &shadowLibPath, const TEString &shadowPdbPath)
{
    if (!shadowLibPath.IsEmpty() && TEFileSystem::Exists(shadowLibPath))
        TEFileSystem::Remove(shadowLibPath);
    if (!shadowPdbPath.IsEmpty() && TEFileSystem::Exists(shadowPdbPath))
        TEFileSystem::Remove(shadowPdbPath);
}

static TEAtomic<uint64_t> s_ShadowCopyCounter{1};

static TEString ResolvePluginLibraryPath(const PluginInfo &info, const TEString &descriptorPath)
{
    TEString libName = GetSharedLibraryName(info.Name);
    TEString descDir = descriptorPath.GetParentPath();

    // 1. Instant check: in the same directory as the descriptor
    TEString sameDirCand = descDir / libName;
    if (TEFileSystem::Exists(sameDirCand))
    {
        return sameDirCand;
    }

    TEString exeDir = PlatformUtils::GetExecutablePath().GetParentPath();
    TEString appDir = PlatformUtils::GetApplicationDirectory();

    // 2. Executable / application plugins directory (e.g. Bin/.../TimeEditor/Plugins/<Name>/<Name>.dll)
    auto tryDir = [&](const TEString &dir) -> TEString
    {
        if (dir.IsEmpty())
            return "";

        TEString pluginCand = dir / "Plugins" / info.Name / libName;
        if (TEFileSystem::Exists(pluginCand))
            return pluginCand;

        TEString pluginFlatCand = dir / "Plugins" / libName;
        if (TEFileSystem::Exists(pluginFlatCand))
            return pluginFlatCand;

        TEString directCand = dir / libName;
        if (TEFileSystem::Exists(directCand))
            return directCand;

        return "";
    };

    TEString found = tryDir(exeDir);
    if (!found.IsEmpty())
        return found;

    if (!appDir.IsEmpty() && appDir != exeDir)
    {
        found = tryDir(appDir);
        if (!found.IsEmpty())
            return found;
    }

    TEString cwd = TEFileSystem::GetCurrentWorkingDirectory();

    // 3. Working directory plugins
    if (!cwd.IsEmpty())
    {
        TEString cwdCand = cwd / "Plugins" / info.Name / libName;
        if (TEFileSystem::Exists(cwdCand))
            return cwdCand;

        TEString cwdFlatCand = cwd / "Plugins" / libName;
        if (TEFileSystem::Exists(cwdFlatCand))
            return cwdFlatCand;
    }

    // 4. In active project plugins
    if (Project::GetActive())
    {
        TEString projCand = Project::GetProjectDirectory() / "Plugins" / info.Name / libName;
        if (TEFileSystem::Exists(projCand))
            return projCand;

        TEString projFlatCand = Project::GetProjectDirectory() / "Plugins" / libName;
        if (TEFileSystem::Exists(projFlatCand))
            return projFlatCand;
    }

    // Default fallback to descriptor parent path
    return descDir / libName;
}

using CreatePluginFn = void (*)(TERef<IPlugin> &);

static TEChannel<PluginProgressMessage> s_AsyncProgressChannel;
static TEScope<ThreadPool> s_AsyncLoadingPool = nullptr;
static TEAtomic<bool> s_AsyncLoadingStarted{false};
static TEAtomic<bool> s_AsyncLoadingComplete{false};
static TEAtomic<bool> s_AsyncLoadingCancelled{false};
static TEMutex s_PluginManagerMutex;
TEArray<PluginInfo> PluginManager::s_DiscoveredPlugins;
TEArray<PluginManager::LoadedPluginInstance> PluginManager::s_LoadedPluginInstances;
TEArray<PluginInfo> PluginManager::s_LoadedPlugins;
size_t PluginManager::s_NextLoadIndex = 0;
bool PluginManager::s_FullyLoaded = false;
bool PluginManager::s_PendingRestart = false;

const TEArray<PluginInfo> &PluginManager::GetLoadedPlugins() { return s_LoadedPlugins; }

const TEArray<PluginInfo> &PluginManager::GetDiscoveredPlugins() { return s_DiscoveredPlugins; }

static TEArray<TEString> s_CustomSearchDirectories;

namespace
{
class ScriptContentPluginInstance : public IPlugin
{
public:
    explicit ScriptContentPluginInstance(const PluginInfo &info) : m_Info(info) {}
    virtual void OnLoad() override {}
    virtual void OnUnload() override {}
    virtual TEString GetName() const override { return m_Info.Name; }
    virtual TEString GetVersion() const override { return m_Info.Version; }
    virtual TEString GetAuthor() const override { return m_Info.Author; }
    virtual TEString GetDescription() const override { return m_Info.Description; }

private:
    PluginInfo m_Info;
};

void RegisterPluginDynamicSchemas(const TEString &pluginDir, const TEString &pluginName)
{
    if (pluginDir.IsEmpty() || !TEFileSystem::Exists(pluginDir))
        return;

    TEString compsDir = pluginDir / "Components";
    if (TEFileSystem::Exists(compsDir) && TEFileSystem::IsDirectory(compsDir))
    {
        auto compFiles = TEFileSystem::GetFiles(compsDir, ".teasset", true);
        for (const auto &f : compFiles)
        {
            TEString line1 = AssetManager::ParseTeAssetLine1Type(f);
            if (line1.Equals("Component", ESearchCase::IgnoreCase) ||
                line1.Equals("ComponentSchema", ESearchCase::IgnoreCase))
            {
                DynamicSchemaRegistry::Get().RegisterSchemaFromFile(f, pluginName);
            }
        }
    }

    auto rootCompFiles = TEFileSystem::GetFiles(pluginDir, ".teasset", false);
    for (const auto &f : rootCompFiles)
    {
        TEString line1 = AssetManager::ParseTeAssetLine1Type(f);
        if (line1.Equals("Component", ESearchCase::IgnoreCase) ||
            line1.Equals("ComponentSchema", ESearchCase::IgnoreCase))
        {
            DynamicSchemaRegistry::Get().RegisterSchemaFromFile(f, pluginName);
        }
    }
}

void RunPluginEntryScript(const TEString &pluginDir, const PluginInfo &info, bool isUnload = false)
{
    if (info.EntryScript.IsEmpty())
        return;

    TEString scriptPath = pluginDir / info.EntryScript;
    if (!TEFileSystem::Exists(scriptPath))
        return;

    TEString src = TEFileSystem::ReadAllText(scriptPath);
    auto program = CreateRef<TScriptProgram>();
    if (TScriptParser::ValidateSource(src, nullptr, program.get()))
    {
        TScriptInterpreter interp;
        interp.LoadProgram(program);
        if (isUnload)
            interp.DispatchDestroy();
        else
            interp.DispatchReady();
    }
}
} // namespace

void PluginManager::Initialize()
{
    TE_CORE_INFO("Initializing Plugin Manager (Discovery)...");
    s_NextLoadIndex = 0;
    s_FullyLoaded = false;
    s_AsyncLoadingStarted = false;
    s_AsyncLoadingComplete = false;
    s_AsyncLoadingCancelled = false;
    DiscoverPlugins();
}

void PluginManager::LoadAllDiscoveredPlugins()
{
    for (const auto &info : s_DiscoveredPlugins)
    {
        if (info.Enabled)
        {
            LoadPlugin(info.Path);
        }
    }
    s_FullyLoaded = true;
}

bool PluginManager::StepLoadNextPlugin(TEString &outCurrentPluginName, size_t &outLoadedCount, size_t &outTotalCount)
{
    size_t totalEnabled = 0;
    for (const auto &p : s_DiscoveredPlugins)
    {
        if (p.Enabled)
            totalEnabled++;
    }

    outTotalCount = totalEnabled;
    {
        TELockGuard<TEMutex> lock(s_PluginManagerMutex);
        outLoadedCount = s_LoadedPluginInstances.Size();
    }

    while (s_NextLoadIndex < s_DiscoveredPlugins.Size())
    {
        const auto &info = s_DiscoveredPlugins[s_NextLoadIndex++];
        if (info.Enabled)
        {
            outCurrentPluginName = info.Name;
            LoadPlugin(info.Path);
            {
                TELockGuard<TEMutex> lock(s_PluginManagerMutex);
                outLoadedCount = s_LoadedPluginInstances.Size();
            }
            return true;
        }
    }

    s_FullyLoaded = true;
    outCurrentPluginName = "Ready";
    return false;
}

void PluginManager::StartAsyncLoading()
{
    if (s_AsyncLoadingStarted.exchange(true))
        return;

    s_AsyncLoadingCancelled = false;

    if (s_DiscoveredPlugins.IsEmpty())
    {
        DiscoverPlugins();
    }

    size_t totalEnabled = 0;
    for (const auto &p : s_DiscoveredPlugins)
    {
        if (p.Enabled)
            totalEnabled++;
    }

    if (totalEnabled == 0)
    {
        s_FullyLoaded = true;
        s_AsyncLoadingComplete = true;
        PluginProgressMessage msg;
        msg.PluginName = "Ready";
        msg.LoadedCount = 0;
        msg.TotalCount = 0;
        msg.IsComplete = true;
        s_AsyncProgressChannel.Send(msg);
        return;
    }

    unsigned int hwThreads = TEGetHardwareConcurrency();
    size_t poolThreads = Clamp(hwThreads > 0 ? (size_t)hwThreads : 4u, (size_t)2u, (size_t)8u);

    if (!s_AsyncLoadingPool)
    {
        s_AsyncLoadingPool = CreateScope<ThreadPool>(poolThreads);
    }

    auto completedCount = CreateRef<TEAtomic<size_t>>(0);
    size_t totalPlugins = totalEnabled;

    for (size_t i = 0; i < s_DiscoveredPlugins.Size(); ++i)
    {
        const auto &info = s_DiscoveredPlugins[i];
        if (!info.Enabled)
            continue;

        TEString pluginPath = info.Path;
        TEString pluginName = info.Name;

        s_AsyncLoadingPool->Enqueue(
            [pluginPath, pluginName, totalPlugins, completedCount]()
            {
                if (s_AsyncLoadingCancelled.load())
                    return;

                PluginProgressMessage startMsg;
                startMsg.PluginName = pluginName;
                startMsg.LoadedCount = completedCount->load();
                startMsg.TotalCount = totalPlugins;
                startMsg.IsComplete = false;
                s_AsyncProgressChannel.Send(startMsg);

                LoadPlugin(pluginPath);

                size_t done = completedCount->fetch_add(1) + 1;

                PluginProgressMessage loadedMsg;
                loadedMsg.PluginName = pluginName;
                loadedMsg.LoadedCount = done;
                loadedMsg.TotalCount = totalPlugins;
                loadedMsg.IsComplete = (done >= totalPlugins);
                s_AsyncProgressChannel.Send(loadedMsg);

                if (done >= totalPlugins)
                {
                    s_FullyLoaded = true;
                    s_AsyncLoadingComplete = true;

                    PluginProgressMessage finalMsg;
                    finalMsg.PluginName = "Ready";
                    finalMsg.LoadedCount = totalPlugins;
                    finalMsg.TotalCount = totalPlugins;
                    finalMsg.IsComplete = true;
                    s_AsyncProgressChannel.Send(finalMsg);
                }
            });
    }
}

void PluginManager::CancelAsyncLoading()
{
    s_AsyncLoadingCancelled = true;
    s_AsyncProgressChannel.Close();
}

bool PluginManager::TryGetAsyncProgress(PluginProgressMessage &outMsg)
{
    bool receivedAny = false;
    while (auto msg = s_AsyncProgressChannel.TryReceive())
    {
        outMsg = *msg;
        receivedAny = true;
    }
    return receivedAny;
}

bool PluginManager::IsAsyncLoadingComplete() { return s_AsyncLoadingComplete.load(); }

bool PluginManager::IsFullyLoaded() { return s_FullyLoaded; }

float PluginManager::GetLoadProgress()
{
    size_t total = 0;
    for (const auto &p : s_DiscoveredPlugins)
    {
        if (p.Enabled)
            total++;
    }
    if (total == 0)
        return 1.0f;
    TELockGuard<TEMutex> lock(s_PluginManagerMutex);
    return (float)s_LoadedPluginInstances.Size() / (float)total;
}

void PluginManager::Shutdown()
{
    if (s_LoadedPluginInstances.IsEmpty() && s_DiscoveredPlugins.IsEmpty() && !s_AsyncLoadingPool)
        return;

    TE_CORE_INFO("Shutting down Plugin Manager...");

    // 1. Signal cancellation to background task and close channel
    CancelAsyncLoading();

    // 2. Ensure async loading worker pool has finished and joined immediately
    s_AsyncLoadingPool = nullptr;

    // 3. Cleanly clear all static registries holding plugin objects before unloading plugin DLLs
    CLIRegistry::Get().Clear();
    AssetEditorRegistry::Clear();
    EngineSettingsRegistry::ClearAll();
    EditorWorld::ClearAll();
    TestRegistry::Clear();
    TEReflectionRegistry::Get().ClearPluginRegistrations();

    // Unload in reverse order of loading
    TELockGuard<TEMutex> lock(s_PluginManagerMutex);

    // Step 1: Call OnUnload on all plugin instances and unregister plugin-owned static entries
    for (auto it = s_LoadedPluginInstances.rbegin(); it != s_LoadedPluginInstances.rend(); ++it)
    {
        if (it->Instance)
        {
            TE_CORE_INFO("Unloading plugin: ", it->Info.Name);
            it->Instance->OnUnload();
        }
        if (!it->Info.Name.IsEmpty())
        {
            RenderExtractorRegistry::Get().UnregisterByOwner(it->Info.Name);
            TEHost_UnregisterPluginOwner(it->Info.Name.c_str());
        }
    }

    // Step 2: Destroy all IPlugin shared pointers (both host and plugin singleton) while ALL DLLs remain mapped in
    // memory
    for (auto &inst : s_LoadedPluginInstances)
    {
        inst.Instance.reset();
        if (inst.Module)
        {
            if (auto getInstanceFn =
                    reinterpret_cast<TE_PluginGetInstanceFn>(GetDynamicLibSymbol(inst.Module, "TE_PluginGetInstance")))
            {
                if (auto *instanceSlot = reinterpret_cast<TERef<IPlugin> *>(getInstanceFn()))
                {
                    instanceSlot->reset();
                }
            }
        }
    }
    s_LoadedPlugins.Clear();
    s_DiscoveredPlugins.Clear();
    TEReflectionRegistry::Get().ClearPluginRegistrations();

    // Step 3: Now that zero plugin objects or control blocks exist, safely unload DLL modules
    for (auto &inst : s_LoadedPluginInstances)
    {
        if (inst.Module)
        {
            CloseDynamicLib(inst.Module);
            inst.Module = nullptr;
        }
        CleanupShadowCopy(inst.ShadowLibraryPath, inst.ShadowPdbPath);
    }
    s_LoadedPluginInstances.Clear();
    s_NextLoadIndex = 0;
    s_FullyLoaded = false;
}

static bool HasPluginResourceAssets(const TEString &resourcesDir)
{
    if (resourcesDir.IsEmpty() || !TEFileSystem::Exists(resourcesDir))
        return false;
    return TEFileSystem::Exists(resourcesDir / "Icons");
}

static void ParseCommaList(const TEString &value, TEArray<TEString> &outList)
{
    outList.Clear();
    TEString remaining = value;
    while (!remaining.IsEmpty())
    {
        int comma = remaining.Find(",");
        TEString item = (comma >= 0) ? remaining.Left(comma).Trim() : remaining.Trim();
        if (!item.IsEmpty())
            outList.Add(item);
        if (comma < 0)
            break;
        remaining = remaining.Mid(comma + 1);
    }
}

static bool ParseBoolValue(const TEString &value)
{
    return value.Equals("true", ESearchCase::IgnoreCase) || value == "1" ||
           value.Equals("yes", ESearchCase::IgnoreCase);
}

static void RegisterDiscoveredPlugin(const TEString &descriptorPath, bool isProjectRoot,
                                     TEArray<PluginInfo> &outPlugins)
{
    PluginInfo info;
    if (!PluginManager::ParsePluginDescriptor(descriptorPath, info))
    {
        TE_CORE_WARN("Failed to parse plugin descriptor: ", descriptorPath);
        return;
    }

    if (isProjectRoot)
    {
        info.Category = "Project";
    }

    TEString candResources = descriptorPath.GetParentPath() / "Resources";
    if (HasPluginResourceAssets(candResources))
    {
        info.ResourcesDir = candResources;
    }

    info.LibraryPath = ResolvePluginLibraryPath(info, descriptorPath);

    // Deduplicate by plugin name, preferring an entry whose LibraryPath exists on disk
    // while preserving ResourcesDir from whichever copy actually contains Resources/Icons.
    for (auto &existing : outPlugins)
    {
        if (existing.Name == info.Name)
        {
            if (existing.ResourcesDir.IsEmpty() && !info.ResourcesDir.IsEmpty())
            {
                existing.ResourcesDir = info.ResourcesDir;
            }
            if (!TEFileSystem::Exists(existing.LibraryPath) && TEFileSystem::Exists(info.LibraryPath))
            {
                existing.LibraryPath = info.LibraryPath;
                existing.Path = info.Path;
            }
            return;
        }
    }

    outPlugins.Add(info);
    TE_CORE_INFO("Discovered plugin: ", info.Name, " (", descriptorPath, ")");
}

static void ScanPluginDirectoryRecursive(const TEString &dir, int depth, int maxDepth, bool isProjectRoot,
                                         TEArray<PluginInfo> &outPlugins)
{
    if (dir.IsEmpty() || !TEFileSystem::Exists(dir) || !TEFileSystem::IsDirectory(dir))
        return;

    // UE5-style stop-at-descriptor: if this directory contains a .teplugin,
    // register it and do not recurse into its Source/Content/Assets/Intermediate folders.
    auto descriptors = TEFileSystem::GetFiles(dir, ".teplugin", false);
    if (!descriptors.empty())
    {
        for (const auto &filePath : descriptors)
        {
            RegisterDiscoveredPlugin(filePath, isProjectRoot, outPlugins);
        }
        return;
    }

    if (depth >= maxDepth)
        return;

    auto subDirs = TEFileSystem::GetDirectories(dir, false);
    for (const auto &subDir : subDirs)
    {
        ScanPluginDirectoryRecursive(subDir, depth + 1, maxDepth, isProjectRoot, outPlugins);
    }
}

void PluginManager::DiscoverPlugins()
{
    s_DiscoveredPlugins.Clear();

    struct PluginSearchRoot
    {
        TEString Path;
        bool IsProjectRoot = false;
    };

    TEArray<PluginSearchRoot> searchRoots;

    // 1. Deployed / dev artifacts plugins directory (<ExecutableDir>/Plugins)
    TEString exeDir = PlatformUtils::GetExecutablePath().GetParentPath();
    if (!exeDir.IsEmpty())
    {
        searchRoots.Add({exeDir / "Plugins", false});
    }

    // 2. Engine root plugins directory (shipped, experimental, marketplace, etc.)
    TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    if (!engineRoot.IsEmpty())
    {
        searchRoots.Add({engineRoot / "Plugins", false});
    }

    // 3. Active project plugins directory (<ProjectDir>/Plugins)
    if (Project::GetActive())
    {
        searchRoots.Add({Project::GetProjectDirectory() / "Plugins", true});
    }

    // 4. Custom registered plugin directories (user workspaces & tests)
    for (const auto &customDir : s_CustomSearchDirectories)
    {
        if (!customDir.IsEmpty())
            searchRoots.Add({customDir, false});
    }

    // Deduplicate valid root directories by absolute path
    TEArray<PluginSearchRoot> uniqueRoots;
    for (const auto &root : searchRoots)
    {
        if (root.Path.IsEmpty() || !TEFileSystem::Exists(root.Path) || !TEFileSystem::IsDirectory(root.Path))
            continue;

        TEString absDir = TEFileSystem::GetAbsolutePath(root.Path);
        bool alreadyIncluded = false;
        for (const auto &u : uniqueRoots)
        {
            if (u.Path.Equals(absDir, ESearchCase::IgnoreCase))
            {
                alreadyIncluded = true;
                break;
            }
        }
        if (!alreadyIncluded)
        {
            uniqueRoots.Add({absDir, root.IsProjectRoot});
        }
    }

    constexpr int kMaxScanDepth = 4;
    for (const auto &root : uniqueRoots)
    {
        size_t beforeCount = s_DiscoveredPlugins.size();
        TE_CORE_INFO("Scanning plugins at: ", root.Path);
        ScanPluginDirectoryRecursive(root.Path, 0, kMaxScanDepth, root.IsProjectRoot, s_DiscoveredPlugins);
        size_t foundInRoot = s_DiscoveredPlugins.size() - beforeCount;
        TE_CORE_INFO("Found ", foundInRoot, " plugin(s) in: ", root.Path);
    }

    TE_CORE_INFO("Plugin discovery complete. Total discovered: ", s_DiscoveredPlugins.size());

    if (auto activeProject = Project::GetActive())
    {
        SyncWithProject(activeProject);
    }
}

bool PluginManager::ParsePluginDescriptor(const TEString &path, PluginInfo &outInfo)
{
    outInfo.Path = path;
    outInfo.Enabled = false; // Controlled solely by active .teproj EnabledPlugins

    bool success = TEFileSystem::ForEachLine(path,
                                             [&outInfo](const TEString &line)
                                             {
                                                 int colon = line.Find(":");
                                                 if (colon < 0)
                                                     return true;

                                                 TEString key = line.Left(colon).Trim();
                                                 TEString val = line.Mid(colon + 1).Trim();

                                                 if (key == "Name")
                                                     outInfo.Name = val;
                                                 else if (key == "DisplayName")
                                                     outInfo.DisplayName = val;
                                                 else if (key == "Version")
                                                     outInfo.Version = val;
                                                 else if (key == "EngineVersion")
                                                     outInfo.EngineVersion = val;
                                                 else if (key == "Author")
                                                     outInfo.Author = val;
                                                 else if (key == "Description")
                                                     outInfo.Description = val;
                                                 else if (key == "State")
                                                     outInfo.State = (val == "Shipping") ? EPluginState::Shipping
                                                                                         : EPluginState::Experimental;
                                                 else if (key == "Category")
                                                     outInfo.Category = val;
                                                 else if (key == "SubCategory")
                                                     outInfo.SubCategory = val;
                                                 else if (key == "DocsURL" || key == "Docs")
                                                     outInfo.DocsURL = val;
                                                 else if (key == "SupportURL" || key == "Support")
                                                     outInfo.SupportURL = val;
                                                 else if (key == "MarketplaceURL" || key == "Marketplace")
                                                     outInfo.MarketplaceURL = val;
                                                 else if (key == "Type")
                                                     outInfo.Type = val;
                                                 else if (key == "EntryScript")
                                                     outInfo.EntryScript = val;
                                                 else if (key == "Dependencies")
                                                     ParseCommaList(val, outInfo.Dependencies);
                                                 else if (key == "Tags")
                                                     ParseCommaList(val, outInfo.Tags);
                                                 else if (key == "IsBetaVersion")
                                                     outInfo.IsBetaVersion = ParseBoolValue(val);
                                                 else if (key == "CanContainContent")
                                                     outInfo.CanContainContent = ParseBoolValue(val);

                                                 return true;
                                             });

    return success && !outInfo.Name.IsEmpty();
}

TERef<IPlugin> PluginManager::GetPluginInstance(const TEString &name)
{
    TELockGuard<TEMutex> lock(s_PluginManagerMutex);
    for (const auto &instance : s_LoadedPluginInstances)
    {
        if (instance.Info.Name == name)
            return instance.Instance;
    }
    return nullptr;
}

void PluginManager::LoadPlugin(const TEString &pluginDescriptorPath)
{
    PluginInfo info;
    if (!ParsePluginDescriptor(pluginDescriptorPath, info))
    {
        TE_CORE_ERROR("Failed to parse plugin descriptor: ", pluginDescriptorPath);
        return;
    }

    info.LibraryPath = ResolvePluginLibraryPath(info, pluginDescriptorPath);

    // Check if already loaded
    {
        TELockGuard<TEMutex> lock(s_PluginManagerMutex);
        for (const auto &instance : s_LoadedPluginInstances)
        {
            if (instance.Info.Name == info.Name)
                return;
        }
    }

    struct PluginReflectionScope
    {
        TEString PrevCompOwner;
        TEString PrevRefOwner;
        explicit PluginReflectionScope(const TEString &pluginName)
        {
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
            PrevRefOwner = TEReflectionRegistry::Get().GetRegistrationOwner();
            TEReflectionRegistry::Get().SetRegistrationOwner(pluginName);
            PrevCompOwner = ComponentRegistry::Get().GetCurrentRegistrationPlugin();
            ComponentRegistry::Get().SetCurrentRegistrationPlugin(pluginName);
        }
        ~PluginReflectionScope()
        {
            ComponentRegistry::Get().SetCurrentRegistrationPlugin(PrevCompOwner);
            TEReflectionRegistry::Get().SetRegistrationOwner(PrevRefOwner);
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
        }
    } reflectionScope(info.Name);

    TEString pluginDir = pluginDescriptorPath.GetParentPath();
    RegisterPluginDynamicSchemas(pluginDir, info.Name);

    const bool isScriptOrContent =
        info.Type.Equals("Script", ESearchCase::IgnoreCase) || info.Type.Equals("Content", ESearchCase::IgnoreCase);

    if (isScriptOrContent)
    {
        auto instance = CreateRef<ScriptContentPluginInstance>(info);
        LoadedPluginInstance loaded;
        loaded.Info = info;
        loaded.Module = nullptr;
        loaded.Instance = instance;

        {
            TELockGuard<TEMutex> lock(s_PluginManagerMutex);
            s_LoadedPluginInstances.Add(loaded);
            s_LoadedPlugins.Add(info);
        }

        instance->OnLoad();
        RunPluginEntryScript(pluginDir, info, false);
        TE_CORE_INFO("Loaded zero-C++ designer plugin: ", info.Name, " (Type: ", info.Type, ")");
        return;
    }

    TEString shadowLibPath;
    TEString shadowPdbPath;
    TEString loadTargetPath = info.LibraryPath;
    if (CreateShadowLibraryCopy(info.LibraryPath, info.Name, shadowLibPath, &shadowPdbPath))
    {
        loadTargetPath = shadowLibPath;
    }

    struct ScopedRegistrationOwner
    {
        TEString PrevOwner;
        explicit ScopedRegistrationOwner(const TEString &owner)
            : PrevOwner(TEReflectionRegistry::Get().GetRegistrationOwner())
        {
            TEReflectionRegistry::Get().SetRegistrationOwner(owner);
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
        }
        ~ScopedRegistrationOwner()
        {
            TEReflectionRegistry::Get().SetRegistrationOwner(PrevOwner);
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
        }
    };

    TE_CORE_INFO("Loading plugin library: ", loadTargetPath);
    DynamicLibHandle module = nullptr;
    {
        ScopedRegistrationOwner ownerScope(info.Name);
        module = OpenDynamicLib(loadTargetPath);
    }
    if (!module)
    {
        TE_CORE_ERROR("Failed to load plugin library: ", loadTargetPath, ". Error: ", GetDynamicLibError());
        CleanupShadowCopy(shadowLibPath, shadowPdbPath);
        return;
    }

    auto initFn = reinterpret_cast<TE_PluginInitFn>(GetDynamicLibSymbol(module, "TE_PluginInit"));
    auto getInstanceFn = reinterpret_cast<TE_PluginGetInstanceFn>(GetDynamicLibSymbol(module, "TE_PluginGetInstance"));
    if (!initFn || !getInstanceFn)
    {
        TE_CORE_ERROR("Failed to find TE_PluginInit / TE_PluginGetInstance symbols in library: ", loadTargetPath);
        CloseDynamicLib(module);
        CleanupShadowCopy(shadowLibPath, shadowPdbPath);
        return;
    }

    if (!initFn(&GetPluginHostAPI(), TE_PLUGIN_API_VERSION))
    {
        TE_CORE_ERROR("TE_PluginInit failed or rejected API version for plugin: ", info.Name);
        CloseDynamicLib(module);
        CleanupShadowCopy(shadowLibPath, shadowPdbPath);
        return;
    }

    auto *instanceSlot = reinterpret_cast<TERef<IPlugin> *>(getInstanceFn());
    TERef<IPlugin> instance = instanceSlot ? *instanceSlot : nullptr;
    if (!instance)
    {
        TE_CORE_ERROR("TE_PluginGetInstance returned nullptr for plugin: ", info.Name);
        auto shutdownFn = reinterpret_cast<TE_PluginShutdownFn>(GetDynamicLibSymbol(module, "TE_PluginShutdown"));
        if (shutdownFn)
            shutdownFn();
        CloseDynamicLib(module);
        CleanupShadowCopy(shadowLibPath, shadowPdbPath);
        return;
    }

    LoadedPluginInstance loaded;
    loaded.Info = info;
    loaded.Module = module;
    loaded.ShadowLibraryPath = shadowLibPath;
    loaded.ShadowPdbPath = shadowPdbPath;
    loaded.Instance = instance;

    {
        TELockGuard<TEMutex> lock(s_PluginManagerMutex);
        s_LoadedPluginInstances.Add(loaded);
        s_LoadedPlugins.Add(info);
    }

    TE_CORE_INFO("Loaded and initializing plugin: ", info.Name);
    {
        ScopedRegistrationOwner ownerScope(info.Name);
        instance->OnLoad();
        instance->RegisterTests();
    }
}

void PluginManager::UnloadPlugin(const TEString &name)
{
    TELockGuard<TEMutex> lock(s_PluginManagerMutex);
    for (size_t i = 0; i < s_LoadedPluginInstances.Size(); ++i)
    {
        if (s_LoadedPluginInstances[i].Info.Name == name)
        {
            TEString pluginDir = s_LoadedPluginInstances[i].Info.Path.GetParentPath();
            RunPluginEntryScript(pluginDir, s_LoadedPluginInstances[i].Info, true);
            if (s_LoadedPluginInstances[i].Module)
            {
                s_LoadedPluginInstances[i].Instance.reset();
                auto shutdownFn = reinterpret_cast<TE_PluginShutdownFn>(
                    GetDynamicLibSymbol(s_LoadedPluginInstances[i].Module, "TE_PluginShutdown"));
                if (shutdownFn)
                    shutdownFn();
            }
            else if (s_LoadedPluginInstances[i].Instance)
            {
                s_LoadedPluginInstances[i].Instance->OnUnload();
                s_LoadedPluginInstances[i].Instance.reset();
            }
            DynamicSchemaRegistry::Get().UnloadPluginSchemas(name);
            GameplayMessageBus::Get().UnsubscribeByOwner(name);
            if (s_LoadedPluginInstances[i].Module)
            {
                using UnregisterFn = void (*)();
                TEString unregSym = TEString("TEHT_UnregisterModule_") + name;
                auto unregFn = reinterpret_cast<UnregisterFn>(
                    GetDynamicLibSymbol(s_LoadedPluginInstances[i].Module, unregSym.c_str()));
                if (unregFn)
                    unregFn();

                TEReflectionRegistry::Get().UnregisterByOwner(name);
                CloseDynamicLib(s_LoadedPluginInstances[i].Module);
                CleanupShadowCopy(s_LoadedPluginInstances[i].ShadowLibraryPath,
                                  s_LoadedPluginInstances[i].ShadowPdbPath);
            }
            s_LoadedPluginInstances.RemoveAt(i);
            break;
        }
    }

    for (size_t i = 0; i < s_LoadedPlugins.Size(); ++i)
    {
        if (s_LoadedPlugins[i].Name == name)
        {
            s_LoadedPlugins.RemoveAt(i);
            break;
        }
    }
}

bool PluginManager::CreateShadowLibraryCopy(const TEString &sourceLibPath, const TEString &moduleName,
                                            TEString &outShadowLibPath, TEString *outShadowPdbPath)
{
    if (sourceLibPath.IsEmpty() || !TEFileSystem::Exists(sourceLibPath))
        return false;

    TEString parentDir = sourceLibPath.GetParentPath();
    TEString hotDir = parentDir / ".hot";
    TEFileSystem::CreateDirectories(hotDir);

    uint64_t stamp = s_ShadowCopyCounter.fetch_add(1);
    TEString ext = GetSharedLibraryExtension();
    TEString cleanMod = moduleName.IsEmpty() ? sourceLibPath.GetStem() : moduleName;
    outShadowLibPath = hotDir / (cleanMod + "_" + TEString::FromUInt64(stamp) + ext);

    if (!TEFileSystem::CopyFile(sourceLibPath, outShadowLibPath, true))
    {
        outShadowLibPath = "";
        return false;
    }

#ifdef TE_PLATFORM_WINDOWS
    TEString srcPdb = parentDir / (sourceLibPath.GetStem() + ".pdb");
    if (outShadowPdbPath)
    {
        if (TEFileSystem::Exists(srcPdb))
        {
            TEString dstPdb = hotDir / (cleanMod + "_" + TEString::FromUInt64(stamp) + ".pdb");
            if (TEFileSystem::CopyFile(srcPdb, dstPdb, true))
                *outShadowPdbPath = dstPdb;
        }
    }
#else
    (void)outShadowPdbPath;
#endif
    return true;
}

bool PluginManager::ReloadNativePlugin(const TEString &name)
{
    TEString descriptorPath;
    {
        TELockGuard<TEMutex> lock(s_PluginManagerMutex);
        for (const auto &inst : s_LoadedPluginInstances)
        {
            if (inst.Info.Name == name)
            {
                descriptorPath = inst.Info.Path;
                break;
            }
        }
    }

    if (descriptorPath.IsEmpty())
    {
        for (const auto &info : s_DiscoveredPlugins)
        {
            if (info.Name == name)
            {
                descriptorPath = info.Path;
                break;
            }
        }
    }

    if (descriptorPath.IsEmpty() || !TEFileSystem::Exists(descriptorPath))
    {
        TE_CORE_ERROR("ReloadNativePlugin: Descriptor not found for plugin '", name, "'.");
        return false;
    }

    if (IsPluginLoaded(name))
        UnloadPlugin(name);

    LoadPlugin(descriptorPath);
    return IsPluginLoaded(name);
}

bool PluginManager::IsPluginEnabled(const TEString &name)
{
    for (const auto &info : s_DiscoveredPlugins)
    {
        if (info.Name == name)
            return info.Enabled;
    }
    return false;
}

bool PluginManager::HasPendingRestart() { return s_PendingRestart; }

void PluginManager::SyncWithProject(TERef<Project> project)
{
    if (!project)
        return;

    const auto &config = project->GetConfig();
    for (auto &info : s_DiscoveredPlugins)
    {
        const bool shouldEnable = config.EnabledPlugins.Contains(info.Name);
        info.Enabled = shouldEnable;

        if (!shouldEnable && IsPluginLoaded(info.Name))
        {
            UnloadPlugin(info.Name);
        }
        else if (shouldEnable && !IsPluginLoaded(info.Name))
        {
            LoadPlugin(info.Path);
        }
    }
}

void PluginManager::SetPluginEnabled(const TEString &name, bool enabled)
{
    for (auto &info : s_DiscoveredPlugins)
    {
        if (info.Name == name)
        {
            if (info.Enabled != enabled && !info.LibraryPath.IsEmpty())
            {
                s_PendingRestart = true;
                TE_CORE_WARN("Plugin '{0}' state changed; restart the Editor to apply native plugin changes.",
                             name.c_str());
            }
            info.Enabled = enabled;

            if (auto activeProject = Project::GetActive())
            {
                auto &config = activeProject->GetConfig();
                if (enabled)
                {
                    if (!config.EnabledPlugins.Contains(name))
                        config.EnabledPlugins.Add(name);
                }
                else
                {
                    config.EnabledPlugins.Remove(name);
                }
                TEString projPath = Project::GetProjectFilePath();
                if (projPath.empty())
                    projPath = Project::GetProjectDirectory() / (config.Name + ".teproj");
                Project::SaveActive(projPath);
            }

            // Zero-C++ Script/Content plugins hot-toggle instantly without editor restart!
            const bool isHotToggleable = info.Type.Equals("Script", ESearchCase::IgnoreCase) ||
                                         info.Type.Equals("Content", ESearchCase::IgnoreCase);
            if (isHotToggleable)
            {
                if (enabled)
                    LoadPlugin(info.Path);
                else
                    UnloadPlugin(name);
            }
            break;
        }
    }
}

void PluginManager::AddCustomSearchDirectory(const TEString &dir)
{
    if (dir.IsEmpty())
        return;
    for (const auto &existing : s_CustomSearchDirectories)
    {
        if (existing.Equals(dir, ESearchCase::IgnoreCase))
            return;
    }
    s_CustomSearchDirectories.Add(dir);
}

bool PluginManager::IsPluginLoaded(const TEString &name)
{
    TELockGuard<TEMutex> lock(s_PluginManagerMutex);
    for (const auto &inst : s_LoadedPluginInstances)
    {
        if (inst.Info.Name == name)
            return true;
    }
    return false;
}

bool PluginManager::CreateUserPlugin(const TEString &pluginsRootDir, const TEString &name, const TEString &author,
                                     const TEString &description, const TEString &pluginType,
                                     bool includeSampleComponent, TEString &outDescriptorPath)
{
    TEString cleanName;
    for (size_t i = 0; i < name.Length(); ++i)
    {
        char c = name[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')
            cleanName += c;
    }
    if (cleanName.IsEmpty() || pluginsRootDir.IsEmpty())
        return false;

    TEString pluginDir = pluginsRootDir / cleanName;
    TEFileSystem::CreateDirectories(pluginDir / "Components");
    TEFileSystem::CreateDirectories(pluginDir / "Scripts");
    TEFileSystem::CreateDirectories(pluginDir / "Assets");

    TEString resolvedType = pluginType.IsEmpty() ? TEString("Script") : pluginType;
    TEString resolvedAuthor = author.IsEmpty() ? TEString("Creator") : author;
    TEString resolvedDesc = description.IsEmpty() ? (cleanName + " user plugin") : description;

    TEString descContent;
    descContent += "Name: " + cleanName + "\n";
    descContent += "Version: 1.0.0\n";
    descContent += "Author: " + resolvedAuthor + "\n";
    descContent += "Description: " + resolvedDesc + "\n";
    descContent += "Type: " + resolvedType + "\n";
    const bool isScript = resolvedType.Equals("Script", ESearchCase::IgnoreCase);
    const bool isNative = resolvedType.Equals("Native", ESearchCase::IgnoreCase);
    const bool isHybrid = resolvedType.Equals("Hybrid", ESearchCase::IgnoreCase);

    if (isScript || isHybrid)
    {
        descContent += "EntryScript: Scripts/plugin_main.teasset\n";
    }
    descContent += "State: Experimental\n";
    descContent += "Category: Project\n";
    descContent += "SubCategory: Gameplay\n";

    outDescriptorPath = pluginDir / (cleanName + ".teplugin");
    if (!TEFileSystem::WriteAllText(outDescriptorPath, descContent))
        return false;

    if (includeSampleComponent)
    {
        TEString compName = cleanName + "Component";
        TEString compSchema;
        compSchema += "Component: " + compName + "\n";
        compSchema += "DisplayName: " + cleanName + " Data\n";
        compSchema += "Category: User Plugins\n";
        compSchema += "Prop: Enabled|bool|Enabled|true\n";
        compSchema += "Prop: Value|float|Value|100.0\n";
        compSchema += "Prop: Tag|string|Tag|Default\n";
        TEFileSystem::WriteAllText(pluginDir / "Components" / (compName + ".teasset"), compSchema);
    }

    if (isScript || isHybrid)
    {
        TEString scriptSrc;
        scriptSrc += "// AssetType: TScript\n";
        scriptSrc += "fn ready() {\n";
        scriptSrc += "    broadcast_message(\"Plugin.Loaded\", \"" + cleanName + "\")\n";
        scriptSrc += "}\n";
        TEFileSystem::WriteAllText(pluginDir / "Scripts/plugin_main.teasset", scriptSrc);
    }

    if (isNative || isHybrid)
    {
        TEFileSystem::CreateDirectories(pluginDir / "Include");
        TEFileSystem::CreateDirectories(pluginDir / "Source");

        TEString hdrSrc;
        hdrSrc += "#pragma once\n";
        hdrSrc += "#include \"Plugin/IPlugin.hpp\"\n\n";
        hdrSrc += "class " + cleanName + " : public IPlugin\n";
        hdrSrc += "{\npublic:\n";
        hdrSrc += "    void OnLoad() override;\n";
        hdrSrc += "    void OnUnload() override;\n";
        hdrSrc += "    TEString GetName() const override { return \"" + cleanName + "\"; }\n";
        hdrSrc += "    TEString GetVersion() const override { return \"1.0.0\"; }\n";
        hdrSrc += "    TEString GetAuthor() const override { return \"" + resolvedAuthor + "\"; }\n";
        hdrSrc += "    TEString GetDescription() const override { return \"" + resolvedDesc + "\"; }\n";
        hdrSrc += "};\n";
        TEFileSystem::WriteAllText(pluginDir / "Include" / (cleanName + ".hpp"), hdrSrc);

        TEString cppSrc;
        cppSrc += "#include \"PreRequisites.h\"\n";
        cppSrc += "#include \"" + cleanName + ".hpp\"\n\n";
        cppSrc += "void " + cleanName + "::OnLoad()\n";
        cppSrc += "{\n";
        cppSrc += "    TE_CORE_INFO(\"Loaded plugin: " + cleanName + "\");\n";
        cppSrc += "}\n\n";
        cppSrc += "void " + cleanName + "::OnUnload()\n";
        cppSrc += "{\n";
        cppSrc += "    TE_CORE_INFO(\"Unloaded plugin: " + cleanName + "\");\n";
        cppSrc += "}\n\n";
        cppSrc += "TE_DEFINE_PLUGIN(" + cleanName + ")\n";
        TEFileSystem::WriteAllText(pluginDir / "Source" / (cleanName + ".cpp"), cppSrc);
    }

    AddCustomSearchDirectory(pluginsRootDir);
    return true;
}
