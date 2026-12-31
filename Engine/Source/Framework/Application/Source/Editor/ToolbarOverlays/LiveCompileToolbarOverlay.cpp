#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/LiveCompileToolbarOverlay.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Layers/EditorLayer.hpp"
#include "Log.h"
#include "Plugin/PluginManager.hpp"
#include "Project/Project.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptHeaderGen.hpp"
#include "Threading/Threading.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
struct LiveCompileState
{
    bool ModalOpen = false;
    bool IsRunning = false;
    bool PendingMainThreadReload = false;
    bool PendingBuildSucceeded = false;
    bool LastFinished = false;
    bool LastSucceeded = false;
    bool RefreshPremakeNext = false;
    TEString Status = "Ready.";
    TEString ProjectDir;
    TEString ProjectName;
    uint64_t GenerationBefore = 0;
    TEArray<TEString> ModulesToReload;
    TEArray<TEString> ConsoleLogs;
};

static TEMutexValue<LiveCompileState> s_LiveCompileState;

static TEString GetCurrentBuildConfigName()
{
#if defined(TE_DIST)
    return "Dist";
#elif defined(TE_RELEASE)
    return "Release";
#else
    return "Debug";
#endif
}

static TEString GetPremakeExecutablePath(const TEString &engineRoot)
{
#if defined(TE_PLATFORM_WINDOWS)
    return engineRoot / "ThirdParty/Premake/Windows/premake5.exe";
#elif defined(TE_PLATFORM_MACOS)
    return engineRoot / "ThirdParty/Premake/Mac/premake5";
#else
    return engineRoot / "ThirdParty/Premake/Linux/premake5";
#endif
}

static TEString GetPremakeAction()
{
#if defined(TE_PLATFORM_WINDOWS)
    return "vs2022";
#elif defined(TE_PLATFORM_MACOS)
    return "xcode4";
#else
    return "gmake2";
#endif
}

static TEString GetPremakeCommand(const TEString &engineRoot, const TEString &projectDir)
{
    const TEString premakeExe = GetPremakeExecutablePath(engineRoot);
    const TEString action = GetPremakeAction();
    TEString cmd = "\"" + premakeExe + "\" " + action;
    if (!projectDir.IsEmpty())
        cmd += " --project=\"" + projectDir + "\"";
    return cmd;
}

static TEString GetBuildCommand(const TEString &engineRoot, const TEString &configName)
{
#if defined(TE_PLATFORM_WINDOWS)
    const TEString script = engineRoot / "Scripts/Windows/MSVC/Build.bat";
    return "cmd.exe /c \"set CI=1 && \"" + script + "\" " + configName + "\"";
#elif defined(TE_PLATFORM_MACOS)
    const TEString script = engineRoot / "Scripts/Mac/Xcode/Build.sh";
    return "bash \"" + script + "\" " + configName;
#else
    const TEString script = engineRoot / "Scripts/Linux/Clang/Build.sh";
    return "bash \"" + script + "\" " + configName;
#endif
}

static void AppendOutputLines(LiveCompileState &st, const TEString &prefix, const TEString &raw)
{
    if (raw.IsEmpty())
        return;

    TEArray<TEString> lines = raw.Split('\n');
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (!line.IsEmpty())
            st.ConsoleLogs.Add(prefix + line);
    }
}

static bool HasProjectNativeSources(const TEString &projectDir, TEArray<TEString> &outModules)
{
    outModules.Clear();
    bool hasNative = false;

    if (!projectDir.IsEmpty() && TEFileSystem::Exists(projectDir / "Source"))
        hasNative = true;

    const TEString normProj = projectDir.Replace("\\", "/");
    const auto &discovered = PluginManager::GetDiscoveredPlugins();
    for (size_t i = 0; i < discovered.Num(); ++i)
    {
        const PluginInfo &info = discovered[i];
        const bool isNativeType = info.Type.Equals("Native", ESearchCase::IgnoreCase) ||
                                  info.Type.Equals("Hybrid", ESearchCase::IgnoreCase);
        if (!isNativeType || !info.Enabled)
            continue;

        const TEString normPath = info.Path.Replace("\\", "/");
        const bool inProject =
            info.Category.Equals("Project", ESearchCase::IgnoreCase) ||
            (!normProj.IsEmpty() && normPath.StartsWith(normProj, ESearchCase::IgnoreCase));
        if (inProject)
        {
            hasNative = true;
            outModules.Add(info.Name);
        }
    }

    return hasNative;
}

static void FinalizePendingReloadOnMainThread()
{
    bool shouldReload = false;
    bool buildOk = false;
    uint64_t genBefore = 0;
    TEArray<TEString> modules;

    {
        auto guard = s_LiveCompileState.Lock();
        if (!guard->PendingMainThreadReload)
            return;

        shouldReload = true;
        buildOk = guard->PendingBuildSucceeded;
        genBefore = guard->GenerationBefore;
        modules = guard->ModulesToReload;
        guard->PendingMainThreadReload = false;
        guard->ModulesToReload.Clear();
    }

    if (!shouldReload)
        return;

    size_t reloadedCount = 0;
    size_t failedCount = 0;
    TEArray<TEString> reloadLogs;

    if (buildOk)
    {
        for (size_t i = 0; i < modules.Num(); ++i)
        {
            const TEString &modName = modules[i];
            if (PluginManager::ReloadNativePlugin(modName))
            {
                reloadedCount++;
                reloadLogs.Add("[SUCCESS] Shadow hot-reloaded module: " + modName);
            }
            else
            {
                failedCount++;
                reloadLogs.Add("[ERROR] Failed to shadow hot-reload module: " + modName);
            }
        }
    }

    const uint64_t genAfter = TEReflectionRegistry::Get().GetGeneration();

    auto guard = s_LiveCompileState.Lock();
    for (size_t i = 0; i < reloadLogs.Num(); ++i)
        guard->ConsoleLogs.Add(reloadLogs[i]);

    guard->IsRunning = false;
    guard->LastFinished = true;
    guard->LastSucceeded = buildOk && (failedCount == 0);

    if (guard->LastSucceeded)
    {
        if (genAfter != genBefore)
        {
            guard->ConsoleLogs.Add("[INFO] Reflection generation updated: " + TEString::FromUInt64(genBefore) + " -> " +
                                   TEString::FromUInt64(genAfter));
        }
        guard->Status = reloadedCount > 0
                            ? ("Live Compile succeeded (" + TEString::FromUInt64(reloadedCount) + " module(s) reloaded).")
                            : "Live Compile succeeded.";
        guard->ConsoleLogs.Add("[SUCCESS] " + guard->Status);
    }
    else if (!buildOk)
    {
        guard->Status = "Live Compile failed. Previous loaded binary kept alive.";
        guard->ConsoleLogs.Add("[ERROR] " + guard->Status);
    }
    else
    {
        guard->Status = "Build succeeded, but module reload failed for " + TEString::FromUInt64(failedCount) +
                        " module(s).";
        guard->ConsoleLogs.Add("[ERROR] " + guard->Status);
    }
}

static bool DispatchLiveCompileJob(bool runHeaders, bool refreshPremake, bool runBuild)
{
    const TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    if (engineRoot.IsEmpty())
    {
        auto guard = s_LiveCompileState.Lock();
        guard->ModalOpen = true;
        guard->LastFinished = true;
        guard->LastSucceeded = false;
        guard->Status = "Could not resolve Engine root directory.";
        guard->ConsoleLogs.Add("[ERROR] " + guard->Status);
        return false;
    }

    TEString projectDir;
    TEString assetsDir;
    TEString projectName;
    if (Project::GetActive())
    {
        projectDir = Project::GetProjectDirectory();
        assetsDir = Project::GetAssetDirectory();
        projectName = Project::GetActiveConfig().Name;
    }

    TEArray<TEString> modulesToReload;
    const bool hasNative = HasProjectNativeSources(projectDir, modulesToReload);
    const TEString configName = GetCurrentBuildConfigName();

    {
        auto guard = s_LiveCompileState.Lock();
        if (guard->IsRunning)
            return false;

        guard->ModalOpen = true;
        guard->IsRunning = true;
        guard->PendingMainThreadReload = false;
        guard->PendingBuildSucceeded = false;
        guard->LastFinished = false;
        guard->LastSucceeded = false;
        guard->ProjectDir = projectDir;
        guard->ProjectName = projectName;
        guard->GenerationBefore = TEReflectionRegistry::Get().GetGeneration();
        guard->ModulesToReload = modulesToReload;
        guard->ConsoleLogs.Clear();
        guard->Status = runBuild ? "Starting Live Compile..." : "Refreshing project files...";
        guard->ConsoleLogs.Add("[INFO] Live Compile started (Config: " + configName + ").");
    }

    TaskSystem::Submit(TaskType::CALC,
                       [engineRoot, projectDir, assetsDir, configName, runHeaders, refreshPremake, runBuild,
                        hasNative]()
                       {
                           bool ok = true;

                           // Step 1: Hash-gated TScript -> C++ header generation
                           if (runHeaders && !projectDir.IsEmpty() && TEFileSystem::Exists(assetsDir))
                           {
                               {
                                   auto guard = s_LiveCompileState.Lock();
                                   guard->Status = "Generating TScript C++ headers...";
                               }
                               const TEString genDir = projectDir / "Artifacts/Generated";
                               TEArray<TEString> generated;
                               const bool genOk = TScriptHeaderGen::GenerateForDirectory(assetsDir, genDir, &generated);
                               auto guard = s_LiveCompileState.Lock();
                               if (genOk)
                               {
                                   guard->ConsoleLogs.Add("[INFO] TScriptHeaderGen processed " +
                                                          TEString::FromUInt64(generated.Num()) + " script asset(s).");
                               }
                               else
                               {
                                   ok = false;
                                   guard->ConsoleLogs.Add(
                                       "[ERROR] TScriptHeaderGen reported errors. Check script syntax.");
                               }
                           }

                           // Step 2: Optional Premake refresh (--project=<ProjectDir>)
                           if (ok && refreshPremake)
                           {
                               const TEString premakeExe = GetPremakeExecutablePath(engineRoot);
                               if (!TEFileSystem::Exists(premakeExe))
                               {
                                   ok = false;
                                   auto guard = s_LiveCompileState.Lock();
                                   guard->ConsoleLogs.Add("[ERROR] Premake executable not found: " + premakeExe);
                               }
                               else
                               {
                                   {
                                       auto guard = s_LiveCompileState.Lock();
                                       guard->Status = "Refreshing project files with Premake...";
                                       guard->ConsoleLogs.Add("[INFO] Running Premake project generation...");
                                   }
                                   int exitCode = -1;
                                   TEString stdOut;
                                   TEString stdErr;
                                   const TEString cmd = GetPremakeCommand(engineRoot, projectDir);
                                   const bool ran = PlatformUtils::ExecuteProcess(cmd, engineRoot, exitCode, stdOut,
                                                                                  stdErr);
                                   auto guard = s_LiveCompileState.Lock();
                                   AppendOutputLines(*guard, "[PREMAKE] ", stdOut);
                                   AppendOutputLines(*guard, "[ERROR] ", stdErr);
                                   if (!ran || exitCode != 0)
                                   {
                                       ok = false;
                                       guard->ConsoleLogs.Add("[ERROR] Premake failed with exit code " +
                                                              TEString::FromInt(exitCode) + ".");
                                   }
                               }
                           }

                           // Step 3: Build native modules via official project build script
                           if (ok && runBuild && hasNative)
                           {
                               {
                                   auto guard = s_LiveCompileState.Lock();
                                   guard->Status = "Compiling native module(s)...";
                                   guard->ConsoleLogs.Add("[INFO] Invoking official build script (" + configName +
                                                          ")...");
                               }
                               int exitCode = -1;
                               TEString stdOut;
                               TEString stdErr;
                               const TEString cmd = GetBuildCommand(engineRoot, configName);
                               const bool ran =
                                   PlatformUtils::ExecuteProcess(cmd, engineRoot, exitCode, stdOut, stdErr);
                               auto guard = s_LiveCompileState.Lock();
                               AppendOutputLines(*guard, "[BUILD] ", stdOut);
                               AppendOutputLines(*guard, "[ERROR] ", stdErr);
                               if (!ran || exitCode != 0)
                               {
                                   ok = false;
                                   guard->ConsoleLogs.Add("[ERROR] Build failed with exit code " +
                                                          TEString::FromInt(exitCode) + ".");
                               }
                           }
                           else if (ok && runBuild && !hasNative)
                           {
                               auto guard = s_LiveCompileState.Lock();
                               guard->ConsoleLogs.Add(
                                   "[INFO] No project C++ Source/ or enabled Native/Hybrid plugins detected.");
                           }

                           // Hand off shadow hot-reload to main thread
                           auto guard = s_LiveCompileState.Lock();
                           guard->PendingBuildSucceeded = ok;
                           guard->PendingMainThreadReload = true;
                       });

    return true;
}

static void DrawLightningBoltIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, const TEColor &color)
{
    const float h = size * 0.5f;
    const float w = size * 0.36f;
    // Upper bolt wedge
    dl.AddTriangleFilled(TEVector2(center.x + w * 0.35f, center.y - h),
                         TEVector2(center.x - w * 0.9f, center.y + h * 0.1f),
                         TEVector2(center.x + w * 0.1f, center.y + h * 0.1f), color);
    // Lower bolt wedge
    dl.AddTriangleFilled(TEVector2(center.x + w * 0.9f, center.y - h * 0.12f),
                         TEVector2(center.x - w * 0.1f, center.y - h * 0.12f),
                         TEVector2(center.x - w * 0.35f, center.y + h), color);
}

static void RenderLiveCompileToolbarButton()
{
    const float btnWidth = 34.0f;
    const float btnHeight = 28.0f;
    const bool compiling = LiveCompileToolbarOverlay::IsCompiling();

    bool clicked = TimeGUI::Button("##LiveCompileButton", TEVector2(btnWidth, btnHeight));
    const TEVector4 btnRect = TimeGUI::GetItemRect();
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::BeginTooltip();
        TimeGUI::Text(compiling ? "Live Compile (Running...)" : "Live Compile (TScript Headers + C++ Hot-Reload)");
        TimeGUI::EndTooltip();
    }

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    const TEVector2 center(btnRect.x + btnWidth * 0.5f, btnRect.y + btnHeight * 0.5f);
    const TEColor iconColor = compiling ? TEColor(1.0f, 0.78f, 0.25f, 1.0f) : TEColor(0.45f, 0.92f, 0.62f, 1.0f);
    DrawLightningBoltIcon(dl, center, 17.0f, iconColor);

    if (clicked)
    {
        if (compiling)
            LiveCompileToolbarOverlay::OpenModal();
        else
            LiveCompileToolbarOverlay::StartLiveCompile(false);
    }
}

static void DrawLiveCompileModal()
{
    bool modalOpen = false;
    bool isRunning = false;
    bool lastFinished = false;
    bool lastSucceeded = false;
    bool refreshPremake = false;
    TEString status;
    TEArray<TEString> logs;

    {
        auto guard = s_LiveCompileState.Lock();
        modalOpen = guard->ModalOpen;
        isRunning = guard->IsRunning;
        lastFinished = guard->LastFinished;
        lastSucceeded = guard->LastSucceeded;
        refreshPremake = guard->RefreshPremakeNext;
        status = guard->Status;
        logs = guard->ConsoleLogs;
    }

    if (!modalOpen)
        return;

    if (TimeGUI::BeginModal("Live Compile & Hot-Reload", &modalOpen, TEVector2(760.0f, 520.0f)))
    {
        const UITheme theme = TimeGUI::GetTheme();
        const TEColor statusColor = isRunning ? theme.Warning : (lastFinished ? (lastSucceeded ? theme.Success : theme.Error) : theme.TextPrimary);
        TimeGUI::TextColored(statusColor, status);
        TimeGUI::TextMuted("Runs hash-gated TScriptHeaderGen, optional Premake refresh, official build script, and shadow DLL reload.");
        TimeGUI::Separator();

        TimeGUI::Checkbox("Refresh IDE Project Files (Premake --project) before build", &refreshPremake);

        if (ScopedPanel logPanel{"##LiveCompileLogPanel", TEVector2(0.0f, 340.0f), true})
        {
            if (logs.IsEmpty())
            {
                TimeGUI::TextMuted("[INFO] Ready. Click 'Compile & Reload' to start.");
            }
            else
            {
                for (size_t i = 0; i < logs.Num(); ++i)
                {
                    const TEString &line = logs[i];
                    if (line.Contains("[ERROR]") || line.Contains(": error ") || line.Contains("FAILED"))
                        TimeGUI::TextColored(theme.Error, line);
                    else if (line.Contains("[SUCCESS]") || line.Contains("succeeded"))
                        TimeGUI::TextColored(theme.Success, line);
                    else if (line.Contains("warning", ESearchCase::IgnoreCase))
                        TimeGUI::TextColored(theme.Warning, line);
                    else
                        TimeGUI::Text(line);
                }
            }
        }

        TimeGUI::Separator();
        TimeGUI::BeginRow(10.0f);
        if (isRunning)
            TimeGUI::BeginDisabled(true);

        if (TimeGUI::Button(isRunning ? "Compiling..." : "Compile & Reload", TEVector2(170.0f, 32.0f)) && !isRunning)
            LiveCompileToolbarOverlay::StartLiveCompile(refreshPremake);

        if (TimeGUI::Button("Refresh Project Files", TEVector2(170.0f, 32.0f)) && !isRunning)
            LiveCompileToolbarOverlay::RefreshProjectFiles();

        if (isRunning)
            TimeGUI::EndDisabled();

        if (TimeGUI::Button("Close", TEVector2(100.0f, 32.0f)))
            modalOpen = false;
        TimeGUI::EndRow();

        TimeGUI::EndModal();
    }

    auto guard = s_LiveCompileState.Lock();
    guard->ModalOpen = modalOpen;
    guard->RefreshPremakeNext = refreshPremake;
}

static EditorSessionContributorDesc BuildLiveCompileContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.LiveCompile";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        // Toolbar button
        EditorCommandComponent tbCmd;
        tbCmd.ID = "LiveCompileButton";
        tbCmd.Label = "##LiveCompileButton";
        tbCmd.Tooltip = "Live Compile (TScript Headers + C++ Hot-Reload)";
        EditorPlacementComponent tbPlace;
        tbPlace.Slot = EEditorSlot::ToolbarRight;
        tbPlace.Priority = 2;
        tbPlace.Width = 34.0f;
        tbPlace.CustomDrawFn = RenderLiveCompileToolbarButton;
        tbCmd.Placements.Add(tbPlace);
        EditorWorld::RegisterCommand(tbCmd);

        // Menubar: Build -> Live Compile
        EditorCommandComponent compileCmd;
        compileCmd.ID = "Build.LiveCompile";
        compileCmd.Category = "Build";
        compileCmd.Label = "Live Compile";
        compileCmd.ShortcutDisplay = "Ctrl+Alt+F11";
        compileCmd.ExecuteFn = []() { LiveCompileToolbarOverlay::StartLiveCompile(false); };
        EditorPlacementComponent compilePlace;
        compilePlace.Slot = EEditorSlot::Menubar;
        compilePlace.Priority = 0;
        compileCmd.Placements.Add(compilePlace);
        EditorWorld::RegisterCommand(compileCmd);

        // Menubar: Build -> Refresh Project Files
        EditorCommandComponent refreshCmd;
        refreshCmd.ID = "Build.RefreshProjectFiles";
        refreshCmd.Category = "Build";
        refreshCmd.Label = "Refresh Project Files";
        refreshCmd.ExecuteFn = []() { LiveCompileToolbarOverlay::RefreshProjectFiles(); };
        EditorPlacementComponent refreshPlace;
        refreshPlace.Slot = EEditorSlot::Menubar;
        refreshPlace.Priority = 1;
        refreshCmd.Placements.Add(refreshPlace);
        EditorWorld::RegisterCommand(refreshCmd);

        // Menubar: Build -> Open Live Compile Window
        EditorCommandComponent showCmd;
        showCmd.ID = "Build.LiveCompileWindow";
        showCmd.Category = "Build";
        showCmd.Label = "Live Compile Output...";
        showCmd.ExecuteFn = []() { LiveCompileToolbarOverlay::OpenModal(); };
        EditorPlacementComponent showPlace;
        showPlace.Slot = EEditorSlot::Menubar;
        showPlace.Priority = 2;
        showCmd.Placements.Add(showPlace);
        EditorWorld::RegisterCommand(showCmd);

        // Main-thread completion pump (runs even when modal is closed)
        EditorOverlayComponent pumpOverlay;
        pumpOverlay.OverlayId = "LiveCompile.MainThreadPump";
        pumpOverlay.Priority = 1;
        pumpOverlay.Active = true;
        pumpOverlay.DrawFn = FinalizePendingReloadOnMainThread;
        EditorWorld::RegisterOverlay(pumpOverlay);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(LiveCompileToolbar, BuildLiveCompileContributor);

static EditorModalComponent BuildLiveCompileModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "live_compile";
    m.Title = "Live Compile & Hot-Reload";
    m.Priority = 125;
    m.IsOpenFn = []()
    {
        auto guard = s_LiveCompileState.Lock();
        return guard->ModalOpen;
    };
    m.DrawFn = DrawLiveCompileModal;
    m.OpenForCaptureFn = [](const TEString &) { LiveCompileToolbarOverlay::OpenModal(); };
    m.CloseForCaptureFn = []()
    {
        auto guard = s_LiveCompileState.Lock();
        guard->ModalOpen = false;
    };
    return m;
}

TE_REGISTER_EDITOR_MODAL(LiveCompileModal, BuildLiveCompileModalDesc);
} // namespace

void LiveCompileToolbarOverlay::OpenModal()
{
    auto guard = s_LiveCompileState.Lock();
    guard->ModalOpen = true;
}

bool LiveCompileToolbarOverlay::StartLiveCompile(bool refreshProjectFiles)
{
    return DispatchLiveCompileJob(true, refreshProjectFiles, true);
}

bool LiveCompileToolbarOverlay::RefreshProjectFiles()
{
    return DispatchLiveCompileJob(false, true, false);
}

bool LiveCompileToolbarOverlay::IsCompiling()
{
    auto guard = s_LiveCompileState.Lock();
    return guard->IsRunning;
}
