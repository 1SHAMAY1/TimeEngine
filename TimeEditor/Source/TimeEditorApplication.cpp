#include "CLI/CLIRegistry.hpp"
#include "CLI/ProfileCLICommand.hpp"
#include "Plugin/PluginManager.hpp"
#include "Project/Project.hpp"
#include "Layers/LogoLayer.hpp"
#include "Layers/RuntimeLayer.hpp"
#include "Layers/TestRenderLayer.hpp"
#include "Utils/TEFileSystem.hpp"
#ifdef TE_EDITOR
#include "Layers/EditorLayer.hpp"
#include "Layers/ProjectHubLayer.hpp"
#endif
#include "RendererContext.hpp"
#include "UIEngine.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Application.hpp"
#include "EntryPoint.h"
#include "Crash/EditorCrashHandler.hpp"
#include "IPC/EditorIPC.hpp"

#ifdef _WIN32
// Enable high-performance discrete GPU by default (must be in the main executable, not a DLL)
extern "C"
{
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

#define TE_ENABLE_TEST_RENDER_LAYER 0

static CLIParsedArgs s_EditorParsedArgs;

class TimeEditor : public Application
{
public:
    TimeEditor(const TEString &startProject, const TEString &startScene = "", bool isStandalone = false)
    {
        TE_CORE_INFO("TimeEditor Constructor started (Standalone: {0}).", isStandalone ? "TRUE" : "FALSE");

        if (isStandalone)
        {
            PluginManager::LoadAllDiscoveredPlugins();
            CLIRegistry::Get().InvokeFlagHandlers(s_EditorParsedArgs, TECast<uint32>(ECLITargetApp::Editor));
            if (!startProject.IsEmpty() && TEFileSystem::Exists(startProject))
            {
                TE_CORE_INFO("Loading project for standalone execution: {0}", startProject.c_str());
                Project::Load(startProject);
            }

            TE_CORE_INFO("Launching Standalone RuntimeLayer (Scene: {0})",
                         startScene.IsEmpty() ? "Default" : startScene.c_str());
            PushLayer(CreateRef<RuntimeLayer>(startScene));
            return;
        }

#if TE_ENABLE_TEST_RENDER_LAYER
        TE_CORE_INFO("Launching TestRenderLayer for render testing verification...");
        PushLayer(CreateRef<TestRenderLayer>());
#else
        auto logoLayer = CreateRef<LogoLayer>();
        logoLayer->LogoFinishedDelegate.Add(
            [this, startProject, startScene]()
            {
                if (!startProject.IsEmpty() && TEFileSystem::Exists(startProject))
                {
                    TE_CORE_INFO("Attempting to load project: {0}", startProject.c_str());
#ifdef TE_EDITOR
                    if (Project::Load(startProject))
                    {
                        TE_CORE_INFO("Project loaded successfully. Pushing EditorLayer.");
                        CLIRegistry::Get().InvokeFlagHandlers(s_EditorParsedArgs, TECast<uint32>(ECLITargetApp::Editor));
                        MarkLayerForAddition(CreateRef<EditorLayer>(startScene));
                    }
                    else
                    {
                        TE_CORE_ERROR("Failed to load project from args: {0}", startProject.c_str());
                        CLIRegistry::Get().InvokeFlagHandlers(s_EditorParsedArgs, TECast<uint32>(ECLITargetApp::Editor));
                        MarkLayerForAddition(CreateRef<ProjectHubLayer>());
                    }
#else
                    if (Project::Load(startProject))
                    {
                        TE_CORE_INFO("Project loaded successfully in runtime mode.");
                        CLIRegistry::Get().InvokeFlagHandlers(s_EditorParsedArgs, TECast<uint32>(ECLITargetApp::Runtime));
                        MarkLayerForAddition(CreateRef<RuntimeLayer>(startScene));
                    }
                    else
                    {
                        TE_CORE_ERROR("Failed to load project from args: {0}", startProject.c_str());
                    }
#endif
                }
                else
                {
#ifdef TE_EDITOR
                    TE_CORE_INFO("No valid project argument. Starting Project Hub.");
                    CLIRegistry::Get().InvokeFlagHandlers(s_EditorParsedArgs, TECast<uint32>(ECLITargetApp::Editor));
                    // Start with the Project Hub (Launcher)
                    MarkLayerForAddition(CreateRef<ProjectHubLayer>());
#else
                    TE_CORE_INFO("No project specified for runtime build. Exiting...");
                    Close();
#endif
                }
            });

        PushLayer(logoLayer);
#endif
    }

    virtual ~TimeEditor() override
    {
        EditorIPC::StopServerThread();
        TE_CORE_INFO("TimeEditor Destructor completed.");
    }
};

struct EditorLaunchArgs
{
    TEString startProject = "";
    TEString startScene = "";
    TEString captureUIPath = "";
    TEString recordPath = "";
    TEString apiOverride = "";
    TEString uiOverride = "";
    uint32_t captureUIFrames = 5;
    uint32_t recordFps = 60;
    int windowWidth = 0;
    int windowHeight = 0;
    int vsyncMode = -1; // -1 = default, 0 = off, 1 = on
    int adapterIndex = -1;
    int quitAfterFrames = -1;
    TEString logPath = "";
    TEString logLevel = "";
    TEString crashDir = "";
    TEString configOverride = "";
    TEString execCommand = "";
    bool isStandalone = false;
    bool isHeadless = false;
    bool isNullRhi = false;
    bool newInstance = false;
    bool showHelp = false;
    bool registerOnly = false;
    bool fullscreen = false;
    bool windowed = false;
    bool noSplash = false;
    bool noSound = false;
    bool verbose = false;
    bool gpuValidation = false;
    bool autoPlay = false;
};

static void RegisterTimeEditorFlags()
{
    const uint32 mask = TECast<uint32>(ECLITargetApp::Editor);
    CLIRegistry &cli = CLIRegistry::Get();
    cli.RegisterCommonFlags();
    RegisterBuiltInProfileCommand();
    cli.RegisterFlag({"project", "", "Open a specific .teproj project", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"scene", "", "Open a specific Scene (.teasset)", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"headless", "", "Run without creating a window or swapchain", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"nullrhi", "", "Disable rendering hardware interface", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"new-instance", "", "Bypass single-instance guard and open a new window", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"res", "", "Override initial window resolution (e.g. 1920x1080)", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"fullscreen", "", "Override initial display mode to fullscreen", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"windowed", "", "Override initial display mode to windowed", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"no-splash", "", "Skip the startup logo/splash screen", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"nosound", "", "Disable audio initialization", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"log", "", "Write engine log to <path>", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"log-level", "", "Set log level (trace, debug, info, warn, error)", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"verbose", "", "Enable verbose logging", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"crash-dir", "", "Override crash dump output directory", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"gpu-validation", "", "Enable GPU debug/validation layers", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"d3ddebug", "", "Enable Direct3D debug layer", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"vkvalidation", "", "Enable Vulkan validation layers", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"vsync", "", "Override VSync state (0|1)", "", ECLIFlagType::Int, mask});
    cli.RegisterFlag({"adapter", "", "Select GPU adapter index", "", ECLIFlagType::Int, mask});
    cli.RegisterFlag({"config", "", "Override Engine .ini configuration file", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"exec", "", "Execute console command after startup", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"quit-after", "", "Exit automatically after N frames (CI)", "", ECLIFlagType::Int, mask});
    cli.RegisterFlag({"capture-ui", "", "Capture UI screenshot to <path>", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"capture-frames", "", "Number of frames before UI capture", "5", ECLIFlagType::Int, mask});
    cli.RegisterFlag({"play", "", "Auto-start Play-in-Editor after loading scene", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"pie", "", "Alias for --play", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"record", "", "Record frames to <path> via VideoRecorder", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"record-fps", "", "Target recording frame rate", "60", ECLIFlagType::Int, mask});
    cli.RegisterFlag({"register", "", "Register .teproj file association and exit", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"game", "", "Launch in standalone game mode", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"server", "", "Launch in server mode", "false", ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"standalone", "", "Launch in standalone mode", "false", ECLIFlagType::Bool, mask});
}

static TEString StripQuotes(TEString val)
{
    if (val.StartsWith("\"") && val.EndsWith("\"") && val.Length() >= 2)
        return val.Substr(1, val.Length() - 2);
    return val;
}

static EditorLaunchArgs ParseLaunchArgs(int argc, char **argv)
{
    RegisterTimeEditorFlags();
    s_EditorParsedArgs = CLIRegistry::Get().Parse(argc, argv, false);
    const CLIParsedArgs &p = s_EditorParsedArgs;

    EditorLaunchArgs args;
    args.showHelp = p.GetBool("help", false);
    if (args.showHelp)
        return args;

    args.registerOnly = p.GetBool("register", false);
    if (args.registerOnly)
        return args;

    args.apiOverride = p.GetString("api");
    args.uiOverride = p.GetString("ui");
    args.isNullRhi = p.GetBool("nullrhi", false);
    args.isHeadless = p.GetBool("headless", false);
    args.newInstance = p.GetBool("new-instance", false);

    TEString res = p.GetString("res");
    if (!res.IsEmpty())
    {
        int xPos = static_cast<int>(res.find('x'));
        if (xPos < 0)
            xPos = static_cast<int>(res.find('X'));
        if (xPos > 0)
        {
            args.windowWidth = res.Substr(0, static_cast<size_t>(xPos)).ToInt();
            args.windowHeight = res.Substr(static_cast<size_t>(xPos + 1)).ToInt();
        }
    }

    if (p.GetBool("fullscreen", false))
    {
        args.fullscreen = true;
        args.windowed = false;
    }
    if (p.GetBool("windowed", false))
    {
        args.windowed = true;
        args.fullscreen = false;
    }

    args.noSplash = p.GetBool("no-splash", false);
    args.noSound = p.GetBool("nosound", false);
    args.logPath = p.GetString("log");
    args.logLevel = p.GetString("log-level");
    args.verbose = p.GetBool("verbose", false);
    args.crashDir = p.GetString("crash-dir");
    args.gpuValidation = p.GetBool("gpu-validation", false) || p.GetBool("d3ddebug", false) || p.GetBool("vkvalidation", false);
    if (p.HasFlag("vsync"))
        args.vsyncMode = p.GetInt("vsync");
    if (p.HasFlag("adapter"))
        args.adapterIndex = p.GetInt("adapter");
    args.configOverride = p.GetString("config");
    args.execCommand = p.GetString("exec");
    if (p.HasFlag("quit-after"))
        args.quitAfterFrames = p.GetInt("quit-after");
    args.captureUIPath = p.GetString("capture-ui");
    if (p.HasFlag("capture-frames"))
    {
        int n = p.GetInt("capture-frames", 5);
        if (n > 0)
            args.captureUIFrames = static_cast<uint32_t>(n);
    }
    args.autoPlay = p.GetBool("play", false) || p.GetBool("pie", false);
    if (p.HasFlag("record"))
    {
        TEString rec = p.GetString("record");
        args.recordPath = (rec == "true" || rec.IsEmpty()) ? "default" : rec;
    }
    if (p.HasFlag("record-fps"))
    {
        int fps = p.GetInt("record-fps", 60);
        if (fps > 0)
            args.recordFps = static_cast<uint32_t>(fps);
    }
    args.isStandalone = p.GetBool("game", false) || p.GetBool("server", false) || p.GetBool("standalone", false);
    if (p.HasFlag("project"))
        args.startProject = StripQuotes(p.GetString("project"));
    if (p.HasFlag("scene"))
        args.startScene = StripQuotes(p.GetString("scene"));

    for (size_t i = 0; i < p.Positionals.Num(); ++i)
    {
        const TEString &arg = p.Positionals[i];
        if (arg.EndsWith(".teproj"))
        {
            args.startProject = arg;
        }
        else if (arg.EndsWith(".teasset"))
        {
            TEString currentDir = arg.GetParentPath();
            TEString foundProj = "";
            while (!currentDir.empty() && currentDir != currentDir.GetParentPath())
            {
                auto projFiles = TEFileSystem::GetFiles(currentDir, ".teproj", false);
                if (!projFiles.IsEmpty())
                {
                    foundProj = projFiles[0];
                    break;
                }
                currentDir = currentDir.GetParentPath();
            }
            if (!foundProj.empty())
                args.startProject = foundProj;
            args.startScene = arg;
        }
        else if (args.startProject.IsEmpty())
        {
            args.startProject = arg;
        }
    }
    return args;
}

static void PrintTimeEditorUsage()
{
    TEString help = CLIRegistry::Get().FormatHelp("TimeEditor.exe", TECast<uint32>(ECLITargetApp::Editor));
    printf("%s", help.c_str());
}

TEScope<Application> CreateApplication(int argc, char **argv)
{
    if (HeadlessTestRunner::ShouldRunTests(argc, argv))
    {
        HeadlessTestRunner::Run(argc, argv);
        return nullptr;
    }

    TEString executablePath = PlatformUtils::GetExecutablePath();

    // Auto-register .teproj extension if not already pointing to this executable
    if (!PlatformUtils::IsFileAssociationRegistered(".teproj", executablePath))
    {
        TE_CORE_INFO("Registering .teproj file association to: {0}", executablePath.c_str());
        PlatformUtils::RegisterFileAssociation(".teproj", "TimeEngine.Project", executablePath,
                                               "TimeEngine Project File");
    }

    EditorLaunchArgs args = ParseLaunchArgs(argc, argv);
    if (args.showHelp)
    {
        PrintTimeEditorUsage();
        return nullptr;
    }
    if (args.registerOnly)
    {
        TE_CORE_INFO("Registration complete. Exiting...");
        return nullptr;
    }

    TEString &startProject = args.startProject;
    TEString &startScene = args.startScene;
    TEString &captureUIPath = args.captureUIPath;
    TEString &apiOverride = args.apiOverride;
    TEString &uiOverride = args.uiOverride;
    uint32_t &captureUIFrames = args.captureUIFrames;
    bool &isStandalone = args.isStandalone;
    bool &isHeadless = args.isHeadless;

    // Initialize OS Crash Dump Handler
    EditorCrashHandler::Initialize();

    if (args.isNullRhi)
    {
        TE_CORE_INFO(
            "NullRHI mode (-nullrhi) enabled. Skipping window/swapchain creation and exiting cleanly.");
        return nullptr;
    }

    // Check Single-Instance Named Pipe Guard (if another editor is open and not bypassed, forward arguments and exit)
    if (!isStandalone)
    {
        const bool bypassIPC = args.isStandalone || args.newInstance;
        if (EditorIPC::CheckSingleInstanceAndForward(argc, argv, bypassIPC, startProject))
        {
            return nullptr;
        }
        EditorIPC::StartServerThread(startProject);
    }

    // Check if running from a packaged standalone build directory (contains Config/DefaultEngine.ini or Content/)
    TEString appDir = executablePath.GetParentPath();
    TEString defaultEngineIni = appDir / "Config" / "DefaultEngine.ini";
    if (TEFileSystem::Exists(defaultEngineIni))
    {
        isStandalone = true;
        TE_CORE_INFO("Packaged standalone environment detected via {0}", defaultEngineIni.c_str());

        // Parse startup settings from DefaultEngine.ini
        TEFileSystem::ForEachLine(defaultEngineIni,
                                  [&](const TEString &line) -> bool
                                  {
                                      if (line.find("StartScene=") == 0)
                                      {
                                          startScene = line.substr(11);
                                          if (startScene.StartsWith("/") || startScene.StartsWith("\\"))
                                              startScene = startScene.Substr(1);
                                          startScene = appDir / startScene;
                                      }
                                      else if (line.find("ProjectName=") == 0)
                                      {
                                          startProject = line.substr(12);
                                      }
                                      else if (line.find("PreferredAPI=") == 0)
                                      {
                                          TEString apiName = line.substr(13);
                                          if (apiName.Contains("DirectX 11"))
                                              RendererContext::SetAPI(GraphicsAPI::DirectX11);
                                          else if (apiName.Contains("Vulkan"))
                                              RendererContext::SetAPI(GraphicsAPI::Vulkan);
                                          else if (apiName.Contains("OpenGL"))
                                              RendererContext::SetAPI(GraphicsAPI::OpenGL);
                                          else if (apiName.Contains("Metal"))
                                              RendererContext::SetAPI(GraphicsAPI::Metal);
                                          else if (apiName.Contains("OpenGLES") || apiName.Contains("WebGL"))
                                              RendererContext::SetAPI(GraphicsAPI::OpenGLES);
                                      }
                                      return true;
                                  });
    }

    if (!startProject.IsEmpty())
    {
        TEString projPath = startProject;
        TEString configPath = projPath.GetParentPath() / "config" / "ProjectSettings.ini";
        if (TEFileSystem::Exists(configPath))
        {
            bool found = false;
            TEFileSystem::ForEachLine(configPath,
                                      [&](const TEString &line) -> bool
                                      {
                                          if (found)
                                              return false;
                                          if (line.StartsWith("TargetAPI: "))
                                          {
                                              int api = line.Substr(11).ToInt();
                                              RendererContext::SetAPI((GraphicsAPI)api);
                                              found = true;
                                              return false;
                                          }
                                          return true;
                                      });
        }
    }

    if (!apiOverride.IsEmpty())
    {
        TEString lowerApi = apiOverride.ToLower();
        if (lowerApi == "opengl" || lowerApi == "gl")
            RendererContext::SetAPI(GraphicsAPI::OpenGL);
        else if (lowerApi == "opengles" || lowerApi == "gles" || lowerApi == "webgl")
            RendererContext::SetAPI(GraphicsAPI::OpenGLES);
        else if (lowerApi == "vulkan" || lowerApi == "vk")
            RendererContext::SetAPI(GraphicsAPI::Vulkan);
        else if (lowerApi == "dx11" || lowerApi == "d3d11" || lowerApi == "directx11")
            RendererContext::SetAPI(GraphicsAPI::DirectX11);
        else if (lowerApi == "metal")
            RendererContext::SetAPI(GraphicsAPI::Metal);
        else
            TE_CORE_WARN("Unknown --api value '{0}'. Expected: opengl, opengles, vulkan, dx11, metal.",
                         apiOverride.c_str());
    }

    if (!uiOverride.IsEmpty())
    {
        TEString lowerUI = uiOverride.ToLower();
        if (lowerUI == "imgui" || lowerUI == "dearimgui")
        {
            UIEngine::Get().SetBackendType(UIBackendType::DearImGui);
            TE_CORE_INFO("UI backend override via --ui: Dear ImGui");
        }
        else if (lowerUI == "forgeui" || lowerUI == "forge")
        {
            UIEngine::Get().SetBackendType(UIBackendType::ForgeUI);
            TE_CORE_INFO("UI backend override via --ui: ForgeUI");
        }
        else
        {
            TE_CORE_WARN("Unknown --ui value '{0}'. Expected: imgui, forgeui.", uiOverride.c_str());
        }
    }

    if (args.isNullRhi)
    {
        TE_CORE_INFO(
            "NullRHI mode (-nullrhi) enabled. Skipping window/swapchain creation and exiting cleanly.");
        return nullptr;
    }
    if (isHeadless)
    {
        TE_CORE_INFO("Headless mode (--headless) enabled: running with hidden window for offscreen rendering.");
    }

    if (args.windowWidth > 0 && args.windowHeight > 0)
        TE_CORE_INFO("Launch flag --res: {0}x{1}", args.windowWidth, args.windowHeight);
    if (args.fullscreen)
        TE_CORE_INFO("Launch flag --fullscreen enabled.");
    else if (args.windowed)
        TE_CORE_INFO("Launch flag --windowed enabled.");
    if (args.noSplash)
        TE_CORE_INFO("Launch flag --no-splash enabled.");
    if (args.noSound)
        TE_CORE_INFO("Launch flag --nosound enabled.");
    if (!args.logPath.IsEmpty())
        TE_CORE_INFO("Launch flag --log: {0}", args.logPath.c_str());
    if (!args.logLevel.IsEmpty())
        TE_CORE_INFO("Launch flag --log-level: {0}", args.logLevel.c_str());
    if (args.verbose)
        TE_CORE_INFO("Launch flag --verbose enabled.");
    if (!args.crashDir.IsEmpty())
        TE_CORE_INFO("Launch flag --crash-dir: {0}", args.crashDir.c_str());
    if (args.gpuValidation)
        TE_CORE_INFO("Launch flag --gpu-validation enabled.");
    if (args.vsyncMode >= 0)
        TE_CORE_INFO("Launch flag --vsync: {0}", args.vsyncMode);
    if (args.adapterIndex >= 0)
        TE_CORE_INFO("Launch flag --adapter: {0}", args.adapterIndex);
    if (!args.configOverride.IsEmpty())
        TE_CORE_INFO("Launch flag --config: {0}", args.configOverride.c_str());
    if (!args.execCommand.IsEmpty())
        TE_CORE_INFO("Launch flag --exec: {0}", args.execCommand.c_str());
    if (args.quitAfterFrames > 0)
        TE_CORE_INFO("Launch flag --quit-after: {0}", args.quitAfterFrames);

    auto app = CreateScope<TimeEditor>(startProject, startScene, isStandalone);
    if (!captureUIPath.IsEmpty())
        app->SetCaptureUI(captureUIPath, captureUIFrames);
    if (args.isHeadless)
        app->SetHeadless(true);
    if (args.autoPlay)
        app->SetAutoPlay(true);
    if (!args.recordPath.IsEmpty())
    {
        if (args.recordPath == "default")
        {
            if (!args.startProject.IsEmpty())
            {
                TEString projDir = args.startProject;
                int sep = -1;
                for (int idx = static_cast<int>(projDir.Length()) - 1; idx >= 0; --idx)
                {
                    if (projDir[static_cast<size_t>(idx)] == '/' || projDir[static_cast<size_t>(idx)] == '\\')
                    {
                        sep = idx;
                        break;
                    }
                }
                if (sep > 0)
                    projDir = projDir.Substr(0, static_cast<size_t>(sep));
                args.recordPath = projDir + "/Saved/Recordings";
            }
            else
                args.recordPath = "Saved/Recordings";
        }
        app->SetRecordOutput(args.recordPath, args.recordFps, args.isHeadless);
    }
    if (args.quitAfterFrames > 0)
        app->SetQuitAfterFrames(static_cast<uint32_t>(args.quitAfterFrames));
    return app;
}
