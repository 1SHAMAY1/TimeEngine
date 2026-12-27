#include "PreRequisites.h"
#include "Application.hpp"
#include "LaunchArgs.hpp"
#include "IGame.hpp"
#include "AssetManager.hpp"
#include "AssetEditorRegistry.hpp"
#include "Audio/AudioEngine.hpp"
#include "Plugin/PluginManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "Threading/Threading.hpp"
#include "Events/ApplicationEvent.h"
#include "ShortcutManager.hpp"
#include "Layers/ProfilingLayer.hpp"
#include "Layers/RuntimeLayer.hpp"
#include "Layers/TimeGUILayer.hpp"
#include "Time/Ticker.hpp"
#include "Time/Instrumentor.hpp"
#include "Time/Timer.hpp"
#include "Time/Timestep.hpp"
#include "Log.h"
#include "RenderCommand.hpp"
#include "RendererContext.hpp"
#include "TEColor.hpp"
#include "MathEngine.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Video/Include/VideoRecorder.hpp"
#include "TimeGUI.hpp"
#include "IWindow.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "Renderer2D.hpp"

Application *Application::s_Instance = nullptr;

Application::Application() : m_Running(true)
{
    TE_CORE_ASSERT(!s_Instance, "Application already exists!");
    s_Instance = this;

    Log::Init(true, "TimeEngineLog.json");
    MathEngine::Get().Initialize();
    TE_CORE_INFO("Application Constructor called.");

    // Load saved EngineSettings.ini before creating the window or initializing graphics contexts
    auto &settings = GeneralEngineSettings::Get();
    TEString configPath = settings.GetConfigPath() + "EngineSettings.ini";
    if (TEFileSystem::Exists(configPath))
    {
        settings.LoadFromFile(configPath);
    }
    else if (TEFileSystem::Exists("EngineSettings.ini"))
    {
        settings.LoadFromFile("EngineSettings.ini");
    }

    // Validate active GraphicsAPI against compiled backends and switch if unsupported
    auto IsAPISupported = [](GraphicsAPI api) -> bool
    {
        switch (api)
        {
        case GraphicsAPI::DirectX11:
#if defined(TE_SUPPORT_DIRECTX11)
            return true;
#else
            return false;
#endif
        case GraphicsAPI::OpenGL:
#if defined(TE_SUPPORT_OPENGL)
            return true;
#else
            return false;
#endif
        case GraphicsAPI::OpenGLES:
#if defined(TE_SUPPORT_OPENGLES)
            return true;
#else
            return false;
#endif
        case GraphicsAPI::Vulkan:
#if defined(TE_SUPPORT_VULKAN)
            return true;
#else
            return false;
#endif
        case GraphicsAPI::Metal:
#if defined(TE_SUPPORT_METAL)
            return true;
#else
            return false;
#endif
        default:
            return false;
        }
    };

    if (!IsAPISupported(RendererContext::GetAPI()))
    {
        GraphicsAPI targetAPI = GraphicsAPI::None;
#if defined(TE_SUPPORT_DIRECTX11)
        targetAPI = GraphicsAPI::DirectX11;
#elif defined(TE_SUPPORT_OPENGL)
        targetAPI = GraphicsAPI::OpenGL;
#elif defined(TE_SUPPORT_OPENGLES)
        targetAPI = GraphicsAPI::OpenGLES;
#elif defined(TE_SUPPORT_VULKAN)
        targetAPI = GraphicsAPI::Vulkan;
#elif defined(TE_SUPPORT_METAL)
        targetAPI = GraphicsAPI::Metal;
#endif
        if (targetAPI != GraphicsAPI::None)
        {
            TE_CORE_WARN("Requested GraphicsAPI ({0}) is not supported in this build; switching to {1}.",
                         TECast<int>(RendererContext::GetAPI()), TECast<int>(targetAPI));
            RendererContext::SetAPI(targetAPI);
        }
    }

    // Ensure RenderCommand matches active GraphicsAPI from loaded settings
    RenderCommand::RecreateAPI();

    // Initialize Thread pools
    TE_INIT_THREAD(Main);
    TE_INIT_THREAD(Calc);
    TE_INIT_THREAD(AI);
    TE_INIT_THREAD(Widget);
    TE_INIT_THREAD(Gameplay);

    WindowProps windowProps;
    const LaunchArgs &launchArgs = LaunchArgs::Get();
    if (!launchArgs.WindowTitle.IsEmpty())
        windowProps.Title = launchArgs.WindowTitle;
    if (launchArgs.WindowWidth > 0)
        windowProps.Width = launchArgs.WindowWidth;
    if (launchArgs.WindowHeight > 0)
        windowProps.Height = launchArgs.WindowHeight;
    m_Window = IWindow::Create(windowProps);

    switch (RendererContext::GetAPI())
    {
    case GraphicsAPI::DirectX11:
        TE_CORE_INFO("Graphics Backend: DirectX 11 (Version: {0}, GPU: {1})", RenderCommand::GetVersionString(),
                     RenderCommand::GetGPURenderer());
        break;
    case GraphicsAPI::OpenGL:
#if defined(TE_SUPPORT_OPENGL)
        if (!RenderCommand::LoadLoader((void *(*)(const char *))m_Window->GetGLLoaderFunction()))
        {
            TE_CORE_ERROR("Failed to initialize GLAD via RenderCommand!");
            m_Running = false;
            return;
        }
        TE_CORE_INFO("Graphics Backend: OpenGL (Version: {0}, GPU: {1})", RenderCommand::GetVersionString(),
                     RenderCommand::GetGPURenderer());
#else
        TE_CORE_ERROR("OpenGL requested but not supported in this build!");
#endif
        break;
    case GraphicsAPI::OpenGLES:
#if defined(TE_SUPPORT_OPENGLES)
        if (!RenderCommand::LoadLoader((void *(*)(const char *))m_Window->GetGLLoaderFunction()))
        {
            TE_CORE_ERROR("Failed to initialize OpenGL ES 3.0 context via RenderCommand!");
            m_Running = false;
            return;
        }
        TE_CORE_INFO("Graphics Backend: OpenGL ES (Version: {0}, GPU: {1})", RenderCommand::GetVersionString(),
                     RenderCommand::GetGPURenderer());
#else
        TE_CORE_ERROR("OpenGL ES requested but not supported in this build!");
#endif
        break;
    case GraphicsAPI::Metal:
        TE_CORE_INFO("Graphics Backend: Metal (Version: {0}, GPU: {1})", RenderCommand::GetVersionString(),
                     RenderCommand::GetGPURenderer());
        break;
    case GraphicsAPI::Vulkan:
        TE_CORE_INFO("Graphics Backend: Vulkan (Version: {0}, GPU: {1})", RenderCommand::GetVersionString(),
                     RenderCommand::GetGPURenderer());
        break;
    case GraphicsAPI::None:
    default:
        TE_CORE_WARN("Graphics Backend: Unknown / None");
        break;
    }

#ifdef TE_EDITOR
    // === TimeGUI Layer Setup (Initialize while OpenGL context is active) ===
    m_TimeGUILayer = CreateRef<TimeGUILayer>();
    PushOverlay(m_TimeGUILayer);
#else
    PushLayer(CreateRef<RuntimeLayer>());
#endif

    // Release context from Main Thread so Dedicated Render Thread exclusively owns it
    IWindow::MakeContextCurrent(nullptr);
    TaskSystem::InitWidgetThread();
    TaskSystem::InitRenderThread(m_Window->GetNativeWindow());
    TaskSystem::InitAudioThread();

    m_Window->SetEventCallback(
        [this](Event &e)
        {
            for (auto it = m_LayerStack.end(); it != m_LayerStack.begin();)
            {
                if (e.Handled())
                    break;
                (*--it)->OnEvent(e);
            }

            if (e.Handled())
                return;

            EventDispatcher dispatcher(e);

            dispatcher.Dispatch<WindowCloseEvent>(
                [this](WindowCloseEvent &event)
                {
                    TE_CLIENT_INFO("Window close event received.");
                    m_Running = false;
                    return true;
                });

            dispatcher.Dispatch<WindowResizeEvent>(
                [](WindowResizeEvent &event)
                {
                    TE_CLIENT_INFO("Window resized: " + event.ToString());
                    return false;
                });

            dispatcher.Dispatch<WindowFocusEvent>(
                [](WindowFocusEvent &event)
                {
                    TE_CLIENT_INFO("Window gained focus");
                    return false;
                });

            dispatcher.Dispatch<WindowLostFocusEvent>(
                [](WindowLostFocusEvent &event)
                {
                    TE_CLIENT_INFO("Window lost focus");
                    return false;
                });
        });

    // Initialize Audio Subsystem
    AudioEngine::Initialize();

    // Initialize Plugins
    PluginManager::Initialize();
}

Application::~Application()
{
    if (m_Game)
    {
        m_Game->OnGameShutdown();
    }
    TE_CORE_INFO("Application Destructor called.");
}

void Application::Close() { m_Running = false; }

void Application::Run()
{
    TE_CORE_INFO("Application Run started.");

    if (m_Game)
    {
        bool hasRuntimeLayer = false;
        for (Layer *l : m_LayerStack)
        {
            if (l && l->GetName() == "RuntimeLayer")
            {
                hasRuntimeLayer = true;
                break;
            }
        }
        if (!hasRuntimeLayer)
        {
            PushLayer(CreateRef<RuntimeLayer>());
        }

        m_Game->OnGameStart();
    }

    auto lastTime = TETimePoint::Now();
    bool renderInFlight = false;
    TE_PROFILE_THREAD("MainThread");

    while (m_Running)
    {
        TE_PROFILE_FRAME_BEGIN();
        auto currentTime = TETimePoint::Now();
        float timeSeconds = (currentTime - lastTime).AsSecondsF();
        lastTime = currentTime;
        Timestep timestep(timeSeconds);

        // Advance core timer system
        Timer::Update(timestep.GetSeconds());

        auto *profiler = ProfilingLayer::GetInstance();
        if (profiler)
            profiler->OnUpdate();

        // 1. Poll OS / Window events & Game Logic on Main Thread
        //    (Overlaps asynchronously with Frame N-1 executing on RenderThread.)
        {
            TE_PROFILE_CATEGORY("Core", "Window::OnUpdate");
            m_Window->OnUpdate();
        }

        auto gameStartTime = TETimePoint::Now();
        {
            TE_PROFILE_CATEGORY("Game", "Application::GameUpdate");
            if (m_Game)
            {
                TE_PROFILE_CATEGORY("Game", "Game::OnGameUpdate");
                m_Game->OnGameUpdate(timestep.GetSeconds());
            }
            OnUpdate(timestep);
            {
                TE_PROFILE_CATEGORY("Audio", "AudioEngine::OnUpdate");
                AudioEngine::OnUpdate(timestep.GetSeconds());
            }
            for (Layer *layer : m_LayerStack)
            {
                if (layer)
                    layer->OnUpdate(timestep);
            }
        }
        auto gameEndTime = TETimePoint::Now();
        float gameDurationMs = (gameEndTime - gameStartTime).AsMillisecondsF();
        Instrumentor::Get().RecordGameTime(gameDurationMs);
        if (profiler)
            profiler->RecordGameTime(gameDurationMs);

        // Sync boundary: wait for Frame N-1 RenderThread before mutating m_LayerStack,
        // swapping RenderWorld buffers, or touching TimeGUI frame state.
        if (renderInFlight)
        {
            TE_PROFILE_CATEGORY("Core", "WaitRenderFrame");
            TaskSystem::WaitRenderFrame();
            renderInFlight = false;
        }
        if (m_Window && !m_Window->IsVisible() && !m_IsHeadlessCapture)
            m_Window->ShowWindow();

        // Safe point for deferred layer mutations: neither WidgetThread nor RenderThread is iterating m_LayerStack.
        m_LayerStack.ProcessDeferredRemovals();
        ProcessDeferredAdditions();

        // Extract immutable double-buffered RenderWorld snapshots on MainThread
        // so RenderThread never reads live EntityManager concurrently with Frame N+1 updates.
        {
            TE_PROFILE_CATEGORY("Render", "LayerStack::OnExtractRenderWorld");
            for (Layer *layer : m_LayerStack)
            {
                if (layer)
                    layer->OnExtractRenderWorld();
            }
        }

#ifdef TE_EDITOR
        TimeGUI::PrepareGLFWFrame();
        // Enforce single source of truth for UI delta time using engine's unscaled frame time
        float uiDeltaTime = timestep.GetSeconds();
        TimeGUI::GetIO().DeltaTime = uiDeltaTime > 0.0f ? uiDeltaTime : (1.0f / 60.0f);
#endif

        void *drawData = nullptr;

#ifdef TE_EDITOR
        // 2. Stage 1: UI Generation on Dedicated Widget Thread
        TaskSystem::SubmitWidgetFrame(
            [this, &drawData, profiler]()
            {
                static bool s_WidgetThreadNamed = false;
                if (!s_WidgetThreadNamed)
                {
                    TE_PROFILE_THREAD("WidgetThread");
                    s_WidgetThreadNamed = true;
                }
                auto uiStartTime = TETimePoint::Now();
                {
                    TE_PROFILE_CATEGORY("UI", "TimeGUI::Frame");
                    m_TimeGUILayer->Begin();
                    for (Layer *layer : m_LayerStack)
                    {
                        if (layer)
                            layer->OnTimeGUIRender();
                    }
                    drawData = m_TimeGUILayer->End();
                }
                auto uiEndTime = TETimePoint::Now();
                float uiDurationMs = (uiEndTime - uiStartTime).AsMillisecondsF();
                Instrumentor::Get().RecordUITime(uiDurationMs);
                if (profiler)
                    profiler->RecordUITime(uiDurationMs);
            });
        TaskSystem::WaitWidgetFrame(); // Wait for Widget Thread to finish generating draw data
#endif

        // 3. Stage 2: GPU Rasterization on Dedicated Render Thread (async 1-frame-in-flight).
        //    Only fall back to immediate sync when readback/capture/shutdown depends on this exact frame.
        const bool needSyncRender =
            !m_PendingScreenshotPath.IsEmpty() || m_IsHeadlessCapture || !m_RecordOutputPath.IsEmpty() ||
            m_QuitAfterFrames > 0;
        uint32_t winW = m_Window ? m_Window->GetWidth() : 1280;
        uint32_t winH = m_Window ? m_Window->GetHeight() : 720;

        TaskSystem::SubmitRenderFrame(
            [this, drawData, winW, winH, profiler]()
            {
                static bool s_RenderThreadNamed = false;
                if (!s_RenderThreadNamed)
                {
                    TE_PROFILE_THREAD("RenderThread");
                    s_RenderThreadNamed = true;
                }
                auto renderStartTime = TETimePoint::Now();
                {
                    TE_PROFILE_CATEGORY("Render", "RenderThread::Frame");
                    RenderCommand::SetViewport(0, 0, winW, winH);
                    RenderCommand::SetClearColor(TEColor::Black());
                    RenderCommand::Clear();
                    RenderCommand::BeginGpuProfileFrame();

                    // 1. Custom Game Render Hook (if any)
                    if (m_Game)
                    {
                        TE_PROFILE_CATEGORY("Render", "Game::OnGameRender");
                        TE_GPU_PROFILE_SCOPE("Game::OnGameRender");
                        m_Game->OnGameRender();
                    }

                    // 2. Execute layer scene render passes (framebuffers, Renderer2D, RuntimeLayer, lights, etc.)
                    {
                        TE_PROFILE_CATEGORY("Render", "LayerStack::OnRender");
                        TE_GPU_PROFILE_SCOPE("LayerStack::OnRender");
                        for (Layer *layer : m_LayerStack)
                        {
                            if (layer)
                                layer->OnRender();
                        }
                    }

#ifdef TE_EDITOR
                    if (drawData)
                    {
                        TE_PROFILE_CATEGORY("UI", "TimeGUI::RenderDrawData");
                        TE_GPU_PROFILE_SCOPE("TimeGUI::RenderDrawData");
                        // Always restore full-window viewport before UI pass in case any layer/asset-editor
                        // bound a smaller offscreen preview framebuffer during LayerStack::OnRender().
                        RenderCommand::SetViewport(0, 0, winW, winH);
                        TimeGUI::RenderDrawData(drawData);
                    }
#endif
                if (!m_PendingScreenshotPath.IsEmpty())
                {
                    int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                    int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                    if (fbW > 0 && fbH > 0)
                    {
                        TEArray<uint8_t> pixels;
                        pixels.Resize(static_cast<size_t>(fbW) * static_cast<size_t>(fbH) * 4u);
                        RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, pixels.Data());
                        if (AssetManager::ExportImagePNG(m_PendingScreenshotPath, fbW, fbH, 4, pixels.Data()))
                            TE_CORE_INFO("Screenshot saved: {0} ({1}x{2})", m_PendingScreenshotPath.c_str(), fbW, fbH);
                        else
                            TE_CORE_ERROR("Screenshot failed to write: {0}", m_PendingScreenshotPath.c_str());
                    }
                    m_PendingScreenshotPath.Clear();
                }
                if (m_IsHeadlessCapture && !m_CaptureUIPath.IsEmpty() && ++m_CaptureUIFrameCount >= m_CaptureUIFrames)
                {
                    int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                    int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                    if (fbW > 0 && fbH > 0)
                    {
                        TEArray<uint8_t> pixels;
                        pixels.Resize(static_cast<size_t>(fbW) * static_cast<size_t>(fbH) * 4u);
                        RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, pixels.Data());
                        if (AssetManager::ExportImagePNG(m_CaptureUIPath, fbW, fbH, 4, pixels.Data()))
                            TE_CORE_INFO("Headless UI capture saved: {0} ({1}x{2})", m_CaptureUIPath.c_str(), fbW, fbH);
                        else
                            TE_CORE_ERROR("Headless UI capture failed to write: {0}", m_CaptureUIPath.c_str());
                    }
                    m_Running = false;
                }
                if (!m_RecordOutputPath.IsEmpty())
                {
                    int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                    int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                    if (fbW > 0 && fbH > 0)
                    {
                        if (!m_VideoRecorder)
                        {
                            VideoRecordConfig recConfig;
                            recConfig.OutputPath = m_RecordOutputPath;
                            recConfig.Width = static_cast<uint32>(fbW);
                            recConfig.Height = static_cast<uint32>(fbH);
                            recConfig.TargetFps = m_RecordFps;
                            m_VideoRecorder = CreateScope<VideoRecorder>();
                            m_VideoRecorder->Start(recConfig);
                        }
                        if (m_VideoRecorder->IsRecording())
                        {
                            const size_t rowBytes = static_cast<size_t>(fbW) * 4u;
                            const size_t totalBytes = rowBytes * static_cast<size_t>(fbH);
                            if (m_RecordPixels.Size() < totalBytes)
                                m_RecordPixels.Resize(totalBytes);
                            RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, m_RecordPixels.Data());
                            m_VideoRecorder->SubmitFrame(m_RecordPixels.Data(), static_cast<uint32>(fbW),
                                                         static_cast<uint32>(fbH), static_cast<uint32>(rowBytes));
                        }
                    }
                }
                if (m_QuitAfterFrames > 0 && ++m_TotalFramesRendered >= m_QuitAfterFrames)
                {
                    m_Running = false;
                }
                RenderCommand::EndGpuProfileFrame();
                {
                    TE_PROFILE_CATEGORY("Render", "RenderCommand::Present");
                    RenderCommand::Present();
                }
                }
                auto renderEndTime = TETimePoint::Now();
                float renderDurationMs = (renderEndTime - renderStartTime).AsMillisecondsF();
                Instrumentor::Get().RecordRenderTime(renderDurationMs);
                if (profiler)
                    profiler->RecordRenderTime(renderDurationMs);
            });
        if (needSyncRender)
        {
            TE_PROFILE_CATEGORY("Core", "WaitRenderFrame");
            TaskSystem::WaitRenderFrame();
            renderInFlight = false;
            if (m_Window && !m_Window->IsVisible() && !m_IsHeadlessCapture)
                m_Window->ShowWindow();
        }
        else
        {
            renderInFlight = true;
        }

        TE_PROFILE_FRAME_END();
    }

    TE_CORE_INFO("Application Run ended. Cleaning up subsystems...");

    // 1. Shut down dedicated worker threads FIRST (flushes pending render/widget/audio jobs before subsystems are
    // destroyed)
    TaskSystem::ShutdownWidgetThread();
    TaskSystem::ShutdownRenderThread();
    TaskSystem::ShutdownAudioThread();

    // Flush & finalize active video recording deterministically before tearing down engine subsystems
    if (m_VideoRecorder)
    {
        m_VideoRecorder->Stop();
        m_VideoRecorder.reset();
    }
    m_RecordPixels.Clear();

    // 2. Detach & release all active layers WHILE plugin DLLs are still resident in memory
    m_LayerStack.Clear();
    m_LayersToAdd.Clear();
    m_OverlaysToAdd.Clear();
#ifdef TE_EDITOR
    m_TimeGUILayer.reset();
#endif

    // 3. Release registered asset editors while all subsystems and shortcut listeners are still valid
    AssetEditorRegistry::Clear();

    // 4. Shut down shortcuts after layers and asset editors are detached
    ShortcutManager::Shutdown();

    // 5. Release asset prototypes while plugin DLL code is still loaded in memory
    AssetManager::Shutdown();

    // 6. Cleanly clear static registries and unload plugin DLLs via FreeLibrary
    Timer::Shutdown();
    TickerManager::Get().Clear();
    PluginManager::Shutdown();
    TEReflectionRegistry::Get().Clear();
    AudioEngine::Shutdown();

    // 6. Release any allocated GPU buffers and shaders before destroying the graphics context
    m_VertexBuffer.reset();
    m_VertexArray.reset();
    m_IndexBuffer.reset();
    m_Shader.reset();

    // 7. Shut down Math subsystem
    MathEngine::Get().Shutdown();

    // 8. Destroy window and terminate OpenGL/GLFW
    m_Window.reset();
    IWindow::Terminate();
}

void Application::PushLayer(TERef<Layer> layer) { m_LayerStack.PushLayer(layer); }

void Application::PushOverlay(TERef<Layer> overlay) { m_LayerStack.PushOverlay(overlay); }

void Application::PopLayer(TERef<Layer> layer) { m_LayerStack.PopLayer(layer); }

void Application::PopOverlay(TERef<Layer> overlay) { m_LayerStack.PopOverlay(overlay); }

void Application::MarkLayerForRemoval(TERef<Layer> layer) { m_LayerStack.MarkLayerForRemoval(layer); }

void Application::MarkOverlayForRemoval(TERef<Layer> overlay) { m_LayerStack.MarkOverlayForRemoval(overlay); }

void Application::MarkLayerForAddition(TERef<Layer> layer)
{
    if (layer)
        m_LayersToAdd.Add(layer);
}

void Application::MarkOverlayForAddition(TERef<Layer> overlay)
{
    if (overlay)
        m_OverlaysToAdd.Add(overlay);
}

void Application::ProcessDeferredAdditions()
{
    // Process layers to add
    for (const auto &layer : m_LayersToAdd)
    {
        if (layer)
            PushLayer(layer);
    }
    m_LayersToAdd.Empty();

    // Process overlays to add
    for (const auto &overlay : m_OverlaysToAdd)
    {
        if (overlay)
            PushOverlay(overlay);
    }
    m_OverlaysToAdd.Empty();
}
