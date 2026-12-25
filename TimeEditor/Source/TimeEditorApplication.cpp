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

class TimeEditor : public Application
{
public:
    TimeEditor(const TEString &startProject, const TEString &startScene = "", bool isStandalone = false)
    {
        TE_CORE_INFO("TimeEditor Constructor started (Standalone: {0}).", isStandalone ? "TRUE" : "FALSE");

        if (isStandalone)
        {
            PluginManager::LoadAllDiscoveredPlugins();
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
                        MarkLayerForAddition(CreateRef<EditorLayer>(startScene));
                    }
                    else
                    {
                        TE_CORE_ERROR("Failed to load project from args: {0}", startProject.c_str());
                        MarkLayerForAddition(CreateRef<ProjectHubLayer>());
                    }
#else
                    if (Project::Load(startProject))
                    {
                        TE_CORE_INFO("Project loaded successfully in runtime mode.");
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

static EditorLaunchArgs ParseLaunchArgs(int argc, char **argv)
{
    EditorLaunchArgs args;
    for (int i = 1; i < argc; ++i)
    {
        TEString arg = argv[i];
        if (arg == "--help" || arg == "-h")
        {
            args.showHelp = true;
            return args;
        }
        if (arg == "--api" && i + 1 < argc)
        {
            args.apiOverride = argv[++i];
            continue;
        }
        if (arg == "--ui" && i + 1 < argc)
        {
            args.uiOverride = argv[++i];
            continue;
        }
        if (arg == "-nullrhi")
        {
            args.isNullRhi = true;
            continue;
        }
        if (arg == "--headless")
        {
            args.isHeadless = true;
            continue;
        }
        if (arg == "--new-instance")
        {
            args.newInstance = true;
            continue;
        }
        if (arg == "--res" && i + 1 < argc)
        {
            TEString res = argv[++i];
            int xPos = static_cast<int>(res.find('x'));
            if (xPos < 0)
                xPos = static_cast<int>(res.find('X'));
            if (xPos > 0)
            {
                args.windowWidth = res.Substr(0, static_cast<size_t>(xPos)).ToInt();
                args.windowHeight = res.Substr(static_cast<size_t>(xPos + 1)).ToInt();
            }
            continue;
        }
        if (arg == "--fullscreen")
        {
            args.fullscreen = true;
            args.windowed = false;
            continue;
        }
        if (arg == "--windowed")
        {
            args.windowed = true;
            args.fullscreen = false;
            continue;
        }
        if (arg == "--no-splash")
        {
            args.noSplash = true;
            continue;
        }
        if (arg == "--nosound" || arg == "-nosound")
        {
            args.noSound = true;
            continue;
        }
        if (arg == "--log" && i + 1 < argc)
        {
            args.logPath = argv[++i];
            continue;
        }
        if (arg == "--log-level" && i + 1 < argc)
        {
            args.logLevel = argv[++i];
            continue;
        }
        if (arg == "--verbose")
        {
            args.verbose = true;
            continue;
        }
        if (arg == "--crash-dir" && i + 1 < argc)
        {
            args.crashDir = argv[++i];
            continue;
        }
        if (arg == "--gpu-validation" || arg == "-d3ddebug" || arg == "-vkvalidation")
        {
            args.gpuValidation = true;
            continue;
        }
        if (arg == "--vsync" && i + 1 < argc)
        {
            args.vsyncMode = TEString(argv[++i]).ToInt();
            continue;
        }
        if (arg == "--adapter" && i + 1 < argc)
        {
            args.adapterIndex = TEString(argv[++i]).ToInt();
            continue;
        }
        if (arg == "--config" && i + 1 < argc)
        {
            args.configOverride = argv[++i];
            continue;
        }
        if (arg == "--exec" && i + 1 < argc)
        {
            args.execCommand = argv[++i];
            continue;
        }
        if (arg == "--quit-after" && i + 1 < argc)
        {
            args.quitAfterFrames = TEString(argv[++i]).ToInt();
            continue;
        }
        if (arg == "--capture-ui" && i + 1 < argc)
        {
            args.captureUIPath = argv[++i];
            continue;
        }
        if (arg == "--capture-frames" && i + 1 < argc)
        {
            int n = TEString(argv[++i]).ToInt();
            if (n > 0)
                args.captureUIFrames = static_cast<uint32_t>(n);
            continue;
        }
        if (arg == "--play" || arg == "--pie")
        {
            args.autoPlay = true;
            continue;
        }
        if (arg == "--record")
        {
            if (i + 1 < argc && argv[i + 1][0] != '-')
                args.recordPath = argv[++i];
            else
                args.recordPath = "default";
            continue;
        }
        if (arg == "--record-fps" && i + 1 < argc)
        {
            int fps = TEString(argv[++i]).ToInt();
            if (fps > 0)
                args.recordFps = static_cast<uint32_t>(fps);
            continue;
        }
        if (arg == "--register")
        {
            args.registerOnly = true;
            return args;
        }
        else if (arg == "--game" || arg == "-game" || arg == "--server" || arg == "-server" || arg == "--standalone")
        {
            args.isStandalone = true;
        }
        else if (arg == "--project" && (i + 1) < argc)
        {
            args.startProject = argv[++i];
            if (args.startProject.StartsWith("\"") && args.startProject.EndsWith("\"") &&
                args.startProject.Length() >= 2)
                args.startProject = args.startProject.Substr(1, args.startProject.Length() - 2);
        }
        else if (arg == "--scene" && (i + 1) < argc)
        {
            args.startScene = argv[++i];
            if (args.startScene.StartsWith("\"") && args.startScene.EndsWith("\"") && args.startScene.Length() >= 2)
                args.startScene = args.startScene.Substr(1, args.startScene.Length() - 2);
        }
        else if (!arg.StartsWith("-"))
        {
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
    }
    return args;
}

static void PrintTimeEditorUsage()
{
    TE_CORE_INFO("TimeEditor.exe — Usage:");
    TE_CORE_INFO("  TimeEditor.exe [options] [project.teproj | scene.teasset]");
    TE_CORE_INFO("");
    TE_CORE_INFO("Options:");
    TE_CORE_INFO("  --help, -h                  Show this help message and exit");
    TE_CORE_INFO("  --project <path>            Open a specific .teproj project");
    TE_CORE_INFO("  --scene <path>              Open a specific Scene (.teasset)");
    TE_CORE_INFO("  --api <name>                Override graphics API (opengl, opengles, vulkan, dx11, metal)");
    TE_CORE_INFO("  --ui <name>                 Override UI backend (imgui, forgeui)");
    TE_CORE_INFO("  --headless, -nullrhi        Run without creating a window or swapchain");
    TE_CORE_INFO("  --new-instance              Bypass single-instance guard and open a new window");
    TE_CORE_INFO("  --res <WxH>                 Override initial window resolution (e.g. 1920x1080)");
    TE_CORE_INFO("  --fullscreen / --windowed   Override initial display mode");
    TE_CORE_INFO("  --no-splash                 Skip the startup logo/splash screen");
    TE_CORE_INFO("  --nosound, -nosound         Disable audio initialization");
    TE_CORE_INFO("  --log <path>                Write engine log to <path>");
    TE_CORE_INFO("  --log-level <lvl>           Set log level (trace, debug, info, warn, error)");
    TE_CORE_INFO("  --verbose                   Enable verbose logging");
    TE_CORE_INFO("  --crash-dir <path>          Override crash dump output directory");
    TE_CORE_INFO("  --gpu-validation            Enable GPU debug/validation layers (-d3ddebug, -vkvalidation)");
    TE_CORE_INFO("  --vsync <0|1>               Override VSync state");
    TE_CORE_INFO("  --adapter <idx>             Select GPU adapter index");
    TE_CORE_INFO("  --config <ini>              Override Engine .ini configuration file");
    TE_CORE_INFO("  --exec <cmd>                Execute console command after startup");
    TE_CORE_INFO("  --quit-after <n>            Exit automatically after N frames (CI)");
    TE_CORE_INFO("  --game, -game, --standalone Launch in standalone game mode");
    TE_CORE_INFO("  --server, -server           Launch in server mode");
    TE_CORE_INFO("  --capture-ui <path>         Capture UI screenshot to <path>");
    TE_CORE_INFO("  --capture-frames <n>        Number of frames before UI capture (default: 5)");
    TE_CORE_INFO("  --play, --pie               Auto-start Play-in-Editor after loading scene");
    TE_CORE_INFO("  --record <path>             Record frames to <path> via VideoRecorder");
    TE_CORE_INFO("  --record-fps <n>            Target recording frame rate (default: 60)");
    TE_CORE_INFO("  --register                  Register .teproj file association and exit");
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
