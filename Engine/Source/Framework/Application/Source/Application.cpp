#include "PreRequisites.h"
#include "Application.hpp"
#include "AppWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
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
#include "AnimationSubsystem.hpp"
#include "ECS/SystemScheduler.hpp"
#include "TScriptInterpreter.hpp"
#include "Layers/ProfilingLayer.hpp"
#include "Layers/RuntimeLayer.hpp"
#include "Layers/TimeGUILayer.hpp"
#include "Time/Ticker.hpp"
#include "Time/Instrumentor.hpp"
#include "Time/Timer.hpp"
#include "Time/Timestep.hpp"
#include "Log.h"
#include "MaterialLibrary.hpp"
#include "RenderCommand.hpp"
#include "RendererContext.hpp"
#include "ShaderLibrary.hpp"
#include "TEColor.hpp"
#include "TENestedViewportManager.hpp"
#include "TERenderTargetPool.hpp"
#include "MathEngine.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Video/Include/VideoRecorder.hpp"
#include "TimeGUI.hpp"
#include "IWindow.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "Renderer2D.hpp"
#include "UI/UISystems.hpp"

Application *Application::s_Instance = nullptr;

Application::Application() : m_Running(true)
{
    TE_CORE_ASSERT(!s_Instance, "Application already exists!");
    s_Instance = this;

    Log::Init(true, "TimeEngineLog.json");
    MathEngine::Get().Initialize();
    AppWorld::Get().BindActiveResources();
#ifdef TE_EDITOR
    EditorWorld::BindActiveResources();
#endif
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
    if (m_Window)
        RendererContext::SetNativeWindow(m_Window->GetNativeWindow());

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
    // === TimeGUI Screen Setup (Initialize while graphics context is active) ===
    m_TimeGUILayer = CreateRef<TimeGUILayer>();
    PushScreen(TimeGUILayer::BuildScreen(m_TimeGUILayer));
#else
    PushScreen(RuntimeLayer::BuildScreen(CreateRef<RuntimeLayer>()));
#endif

    // Release context from Main Thread so Dedicated Render Thread exclusively owns it
    IWindow::MakeContextCurrent(nullptr);
    TaskSystem::InitWidgetThread();
    TaskSystem::InitRenderThread(m_Window->GetNativeWindow());
    TaskSystem::InitAudioThread();
    TaskSystem::InitPhysicsThread();
    if (m_Window)
        m_Window->SetVSyncMode(GeneralEngineSettings::Get().GetVSyncMode());

    m_Window->SetEventCallback(
        [this](Event &e)
        {
            AppWorld::Get().DispatchEvent(e);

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

void Application::Close()
{
    WindowCloseEvent closeEvent;
    AppWorld::Get().DispatchEvent(closeEvent);
    if (!closeEvent.Handled())
        m_Running = false;
}

void Application::Run()
{
    TE_CORE_INFO("Application Run started.");

    if (m_Game)
    {
        if (!AppWorld::Get().HasScreen("RuntimeLayer"))
        {
            PushScreen(RuntimeLayer::BuildScreen(CreateRef<RuntimeLayer>()));
        }

        m_Game->OnGameStart();
    }

    auto lastTime = TETimePoint::Now();
    bool renderInFlight = false;
    void *lastDrawData = nullptr;
    TE_PROFILE_THREAD("MainThread");

    while (m_Running)
    {
        TE_PROFILE_FRAME_BEGIN();
        auto currentTime = TETimePoint::Now();
        float timeSeconds = (currentTime - lastTime).AsSecondsF();
        lastTime = currentTime;
        const float minFps = GeneralEngineSettings::Get().GetMinFrameRate();
        if (minFps >= 1.0f)
        {
            const float maxDt = 1.0f / minFps;
            if (timeSeconds > maxDt)
                timeSeconds = maxDt;
        }
        Timestep timestep(timeSeconds);

        // Advance core timer system
        Timer::Update(timestep.GetSeconds());

        auto *profiler = ProfilingLayer::GetInstance();
        if (profiler)
        {
            TE_PROFILE_CATEGORY("Core", "Profiler::OnUpdate");
            profiler->OnUpdate();
        }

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
            AppWorld::Get().UpdateScreens(timestep);
        }
        auto gameEndTime = TETimePoint::Now();
        float gameDurationMs = (gameEndTime - gameStartTime).AsMillisecondsF();
        Instrumentor::Get().RecordGameTime(gameDurationMs);
        if (profiler)
            profiler->RecordGameTime(gameDurationMs);

        // Sync boundary: wait only until Frame N-1 RenderThread finishes consuming RenderWorld + ForgeDrawList
        // (before RenderCommand::Present() blocks on VBlank), so WidgetThread overlaps cleanly with VSync wait!
        if (renderInFlight)
        {
            if (m_Window && !m_Window->IsVisible() && !m_IsHeadlessCapture)
            {
                TE_PROFILE_CATEGORY("Core", "WaitRenderFrame");
                TaskSystem::WaitRenderFrame();
                renderInFlight = false;
                m_Window->ShowWindow();
            }
            else
            {
                TE_PROFILE_CATEGORY("Core", "WaitRenderDrawData");
                TaskSystem::WaitRenderDrawDataConsumed();
            }
        }

        // Safe point for deferred screen mutations: neither WidgetThread nor RenderThread is iterating AppWorld
        // screens.
        const bool screensMutated = AppWorld::Get().FlushPendingMutations();
#ifdef TE_EDITOR
        if (screensMutated)
            TimeGUI::RequestRedraw();
#endif

        // Extract immutable double-buffered RenderWorld snapshots on MainThread
        // so RenderThread never reads live EntityManager concurrently with Frame N+1 updates.
        {
            TE_PROFILE_CATEGORY("Render", "AppWorld::ExtractRenderWorlds");
            AppWorld::Get().ExtractRenderWorlds();
        }

#ifdef TE_EDITOR
        // Enforce single source of truth for UI delta time using engine's unscaled frame time
        float uiDeltaTime = timestep.GetSeconds();
        TimeGUI::SetDeltaTime(uiDeltaTime > 0.0f ? uiDeltaTime : (1.0f / 60.0f));
        TimeGUI::PrepareFrame();
#endif

        void *drawData = lastDrawData;

#ifdef TE_EDITOR
        // 2. Stage 1: UI Generation on Dedicated Widget Thread (skip when idle and cached draw data exists)
        if (!lastDrawData || TimeGUI::HasPendingFrameWork())
        {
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
                        AppWorld::Get().RenderTimeGUIScreens();
                        drawData = m_TimeGUILayer->End();
                    }
                    auto uiEndTime = TETimePoint::Now();
                    float uiDurationMs = (uiEndTime - uiStartTime).AsMillisecondsF();
                    Instrumentor::Get().RecordUITime(uiDurationMs);
                    if (profiler)
                        profiler->RecordUITime(uiDurationMs);
                });
            TaskSystem::WaitWidgetFrame(); // Wait for Widget Thread to finish generating draw data
            lastDrawData = drawData;
            TimeGUI::MarkFramePresented();
        }
#endif

        // 3. Stage 2: GPU Rasterization on Dedicated Render Thread (async 1-frame-in-flight).
        //    Only force immediate sync on the exact frame that performs pixel readback, recording, or shutdown.
        const bool needCaptureUiSync =
            m_IsHeadlessCapture && !m_CaptureUIPath.IsEmpty() && (m_CaptureUIFrameCount + 1u >= m_CaptureUIFrames);
        const bool needQuitSync = (m_QuitAfterFrames > 0u) && (m_TotalFramesRendered + 1u >= m_QuitAfterFrames);
        const bool needSyncRender = !m_PendingScreenshotPath.IsEmpty() || needCaptureUiSync ||
                                    !m_RecordOutputPath.IsEmpty() || m_RecordStopRequested || needQuitSync;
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

                    // 2. Execute screen render passes (framebuffers, Renderer2D, RuntimeLayer, lights, etc.)
                    {
                        TE_PROFILE_CATEGORY("Render", "AppWorld::RenderScreens");
                        TE_GPU_PROFILE_SCOPE("AppWorld::RenderScreens");
                        AppWorld::Get().RenderScreens();
                    }

                    // 2b. Flush deferred pure-ECS UI GPU work (textures, fonts, MD_UI materials, TimeHUDScene)
                    //     strictly on RenderThread before TimeGUI rasterization and before waking WidgetThread.
                    {
                        TE_PROFILE_CATEGORY("UI", "UISystemPipeline::FlushRenderThreadWork");
                        TE_GPU_PROFILE_SCOPE("UISystemPipeline::FlushRenderThreadWork");
                        const bool uiAssetsUpdated = UISystemPipeline::FlushRenderThreadWork(winW, winH);
#ifdef TE_EDITOR
                        if (uiAssetsUpdated)
                            TimeGUI::RequestRedraw();
#else
                        (void)uiAssetsUpdated;
#endif
                    }

#ifdef TE_EDITOR
                    if (drawData)
                    {
                        TE_PROFILE_CATEGORY("UI", "TimeGUI::RenderDrawData");
                        TE_GPU_PROFILE_SCOPE("TimeGUI::RenderDrawData");
                        // Always restore full-window viewport before UI pass in case any screen/asset-editor
                        // bound a smaller offscreen preview framebuffer during AppWorld::RenderScreens().
                        RenderCommand::SetViewport(0, 0, winW, winH);
                        TimeGUI::RenderDrawData(drawData);
                        TimeGUI::RenderSecondaryViewports();
                    }
#endif
                    if (!m_PendingScreenshotPath.IsEmpty())
                    {
                        if (m_PendingScreenshotViewportOnly)
                        {
                            TEArray<uint8_t> vpPixels;
                            uint32_t vpW = 0u;
                            uint32_t vpH = 0u;
                            if (m_ViewportReadbackFn && m_ViewportReadbackFn(vpPixels, vpW, vpH) && vpW > 0u &&
                                vpH > 0u)
                            {
                                if (AssetManager::ExportImagePNG(m_PendingScreenshotPath, static_cast<int>(vpW),
                                                                 static_cast<int>(vpH), 4, vpPixels.Data()))
                                    TE_CORE_INFO("Viewport screenshot saved: {0} ({1}x{2})",
                                                 m_PendingScreenshotPath.c_str(), vpW, vpH);
                                else
                                    TE_CORE_ERROR("Viewport screenshot failed to write: {0}",
                                                  m_PendingScreenshotPath.c_str());
                            }
                            else
                            {
                                TE_CORE_WARN("Viewport screenshot skipped: no active scene viewport framebuffer.");
                            }
                        }
                        else
                        {
                            int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                            int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                            if (fbW > 0 && fbH > 0)
                            {
                                TEArray<uint8_t> pixels;
                                pixels.Resize(static_cast<size_t>(fbW) * static_cast<size_t>(fbH) * 4u);
                                RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, pixels.Data());
                                for (size_t i = 3; i < pixels.Num(); i += 4)
                                    pixels[i] = 255u;

                                bool useCropped = false;
                                int exportW = fbW;
                                int exportH = fbH;
                                TEArray<uint8_t> cropped;
                                if (m_PendingScreenshotCropW > 0 && m_PendingScreenshotCropH > 0)
                                {
                                    const int cx = Clamp(m_PendingScreenshotCropX, 0, fbW - 1);
                                    const int cy = Clamp(m_PendingScreenshotCropY, 0, fbH - 1);
                                    const int cw = Clamp(m_PendingScreenshotCropW, 1, fbW - cx);
                                    const int ch = Clamp(m_PendingScreenshotCropH, 1, fbH - cy);
                                    if (cw > 0 && ch > 0 && (cx > 0 || cy > 0 || cw < fbW || ch < fbH))
                                    {
                                        cropped.Resize(static_cast<size_t>(cw) * static_cast<size_t>(ch) * 4u);
                                        const size_t rowBytes = static_cast<size_t>(cw) * 4u;
                                        for (int row = 0; row < ch; ++row)
                                        {
                                            const size_t srcOff =
                                                (static_cast<size_t>(cy + row) * static_cast<size_t>(fbW) +
                                                 static_cast<size_t>(cx)) *
                                                4u;
                                            const size_t dstOff = static_cast<size_t>(row) * rowBytes;
                                            memcpy(cropped.Data() + dstOff, pixels.Data() + srcOff, rowBytes);
                                        }
                                        useCropped = true;
                                        exportW = cw;
                                        exportH = ch;
                                    }
                                }

                                if (AssetManager::ExportImagePNG(m_PendingScreenshotPath, exportW, exportH, 4,
                                                                 useCropped ? cropped.Data() : pixels.Data()))
                                    TE_CORE_INFO("Screenshot saved: {0} ({1}x{2})", m_PendingScreenshotPath.c_str(),
                                                 exportW, exportH);
                                else
                                    TE_CORE_ERROR("Screenshot failed to write: {0}", m_PendingScreenshotPath.c_str());
                            }
                        }
                        m_PendingScreenshotPath.Clear();
                        m_PendingScreenshotViewportOnly = false;
                        m_PendingScreenshotCropX = 0;
                        m_PendingScreenshotCropY = 0;
                        m_PendingScreenshotCropW = 0;
                        m_PendingScreenshotCropH = 0;
                    }
                    if (m_IsHeadlessCapture && !m_CaptureUIPath.IsEmpty() &&
                        ++m_CaptureUIFrameCount >= m_CaptureUIFrames)
                    {
                        if (m_CaptureUIViewportOnly)
                        {
                            TEArray<uint8_t> vpPixels;
                            uint32_t vpW = 0u;
                            uint32_t vpH = 0u;
                            if (m_ViewportReadbackFn && m_ViewportReadbackFn(vpPixels, vpW, vpH) && vpW > 0u &&
                                vpH > 0u)
                            {
                                if (AssetManager::ExportImagePNG(m_CaptureUIPath, static_cast<int>(vpW),
                                                                 static_cast<int>(vpH), 4, vpPixels.Data()))
                                    TE_CORE_INFO("Headless viewport capture saved: {0} ({1}x{2})",
                                                 m_CaptureUIPath.c_str(), vpW, vpH);
                                else
                                    TE_CORE_ERROR("Headless viewport capture failed to write: {0}",
                                                  m_CaptureUIPath.c_str());
                            }
                        }
                        else
                        {
                            int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                            int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                            if (fbW > 0 && fbH > 0)
                            {
                                TEArray<uint8_t> pixels;
                                pixels.Resize(static_cast<size_t>(fbW) * static_cast<size_t>(fbH) * 4u);
                                RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, pixels.Data());
                                for (size_t i = 3; i < pixels.Num(); i += 4)
                                    pixels[i] = 255u;
                                if (AssetManager::ExportImagePNG(m_CaptureUIPath, fbW, fbH, 4, pixels.Data()))
                                    TE_CORE_INFO("Headless UI capture saved: {0} ({1}x{2})", m_CaptureUIPath.c_str(),
                                                 fbW, fbH);
                                else
                                    TE_CORE_ERROR("Headless UI capture failed to write: {0}", m_CaptureUIPath.c_str());
                            }
                        }
                        m_Running = false;
                    }
                    if (m_RecordStopRequested)
                    {
                        if (m_VideoRecorder)
                        {
                            m_VideoRecorder->Stop();
                            m_VideoRecorder.reset();
                        }
                        m_RecordStopRequested = false;
                    }
                    if (!m_RecordOutputPath.IsEmpty())
                    {
                        uint32_t srcW = 0u;
                        uint32_t srcH = 0u;
                        bool gotPixels = false;
                        if (m_RecordViewportOnly)
                        {
                            if (m_ViewportReadbackFn)
                                gotPixels = m_ViewportReadbackFn(m_RecordPixels, srcW, srcH);
                        }
                        else
                        {
                            const int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                            const int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                            if (fbW > 0 && fbH > 0)
                            {
                                srcW = static_cast<uint32_t>(fbW);
                                srcH = static_cast<uint32_t>(fbH);
                                const size_t totalBytes = static_cast<size_t>(srcW) * static_cast<size_t>(srcH) * 4u;
                                if (m_RecordPixels.Size() < totalBytes)
                                    m_RecordPixels.Resize(totalBytes);
                                RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, m_RecordPixels.Data());
                                gotPixels = true;
                            }
                        }

                        if (gotPixels && srcW >= 2u && srcH >= 2u)
                        {
                            EVideoBackend resolvedBackend = m_RecordBackend;
                            if (resolvedBackend == EVideoBackend::Auto)
                            {
                                resolvedBackend = m_RecordOutputPath.EndsWith(".mp4", ESearchCase::IgnoreCase)
                                                      ? EVideoBackend::OpenH264MP4
                                                      : EVideoBackend::ImageSequence;
                            }
                            const uint32_t encW = (resolvedBackend == EVideoBackend::OpenH264MP4) ? (srcW & ~1u) : srcW;
                            const uint32_t encH = (resolvedBackend == EVideoBackend::OpenH264MP4) ? (srcH & ~1u) : srcH;

                            if (!m_VideoRecorder)
                            {
                                VideoRecordConfig recConfig;
                                recConfig.OutputPath = m_RecordOutputPath;
                                recConfig.Width = encW;
                                recConfig.Height = encH;
                                recConfig.TargetFps = m_RecordFps;
                                recConfig.Backend = resolvedBackend;
                                m_VideoRecorder = CreateScope<VideoRecorder>();
                                m_VideoRecorder->Start(recConfig);
                            }
                            if (m_VideoRecorder && m_VideoRecorder->IsRecording())
                            {
                                const uint32_t targetW = m_VideoRecorder->GetConfig().Width;
                                const uint32_t targetH = m_VideoRecorder->GetConfig().Height;
                                const uint32_t srcStride = srcW * 4u;
                                if (srcW >= targetW && srcH >= targetH)
                                {
                                    m_VideoRecorder->SubmitFrame(m_RecordPixels.Data(), targetW, targetH, srcStride);
                                }
                                else
                                {
                                    const size_t dstStride = static_cast<size_t>(targetW) * 4u;
                                    const size_t dstBytes = dstStride * static_cast<size_t>(targetH);
                                    if (m_RecordFrameScratch.Size() != dstBytes)
                                        m_RecordFrameScratch.Resize(dstBytes);
                                    memset(m_RecordFrameScratch.Data(), 0, dstBytes);
                                    const uint32_t copyW = Min(srcW, targetW);
                                    const uint32_t copyH = Min(srcH, targetH);
                                    const size_t copyRowBytes = static_cast<size_t>(copyW) * 4u;
                                    for (uint32_t y = 0; y < copyH; ++y)
                                    {
                                        memcpy(m_RecordFrameScratch.Data() + static_cast<size_t>(y) * dstStride,
                                               m_RecordPixels.Data() + static_cast<size_t>(y) * srcStride,
                                               copyRowBytes);
                                    }
                                    m_VideoRecorder->SubmitFrame(m_RecordFrameScratch.Data(), targetW, targetH,
                                                                 static_cast<uint32_t>(dstStride));
                                }
                            }
                        }
                    }
                    if (m_QuitAfterFrames > 0 && ++m_TotalFramesRendered >= m_QuitAfterFrames)
                    {
                        m_Running = false;
                    }
                    RenderCommand::EndGpuProfileFrame();
                    // Record pure render submission work time excluding blocking VBlank Present() wait
                    const float renderWorkMs = (TETimePoint::Now() - renderStartTime).AsMillisecondsF();
                    Instrumentor::Get().RecordRenderTime(renderWorkMs);
                    if (profiler)
                        profiler->RecordRenderTime(renderWorkMs);
                    // All GPU commands for Frame N (including RenderWorld + ForgeDrawList) are submitted;
                    // wake MainThread + WidgetThread so Frame N+1 UI builds in parallel with VBlank Present()!
                    TaskSystem::SignalRenderDrawDataConsumed();
                    {
                        TE_PROFILE_CATEGORY("Render", "RenderCommand::Present");
                        RenderCommand::Present();
                    }
                }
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

        // Canonical hybrid sleep + yield frame pacer:
        //  1) Half-refresh cadence for backends without native hardware SyncInterval=2 (derived dynamically from live
        //  monitor Hz). 2) Explicit user MaxFrameRate cap when VSync is Off and UnlimitedFrameRate is disabled.
        const GeneralEngineSettings &fpsSettings = GeneralEngineSettings::Get();
        const EVSyncMode vsyncMode = fpsSettings.GetVSyncMode();
        const float maxFps = fpsSettings.GetMaxFrameRate();
        double targetFrameMs = 0.0;
        if (vsyncMode == EVSyncMode::Half && !RenderCommand::SupportsNativeHalfVSync())
        {
            const float rawRefreshMs =
                m_Window ? m_Window->GetRefreshIntervalMs() : RenderCommand::GetRefreshIntervalMs();
            const double safeRefreshMs =
                (rawRefreshMs >= 2.0f && rawRefreshMs <= 50.0f) ? static_cast<double>(rawRefreshMs) : 16.6667;
            targetFrameMs = safeRefreshMs * 2.0;
        }
        else if (!m_IsHeadlessCapture && !fpsSettings.IsUnlimitedFrameRate() && maxFps > 0.0f &&
                 vsyncMode == EVSyncMode::Off)
        {
            targetFrameMs = 1000.0 / static_cast<double>(maxFps);
        }

        if (targetFrameMs > 0.0)
        {
            double elapsedMs = static_cast<double>((TETimePoint::Now() - currentTime).AsMillisecondsF());
            if (elapsedMs + 2.0 < targetFrameMs)
            {
                const uint32_t sleepMs = static_cast<uint32_t>(targetFrameMs - elapsedMs - 1.5);
                if (sleepMs > 0)
                    TESleepForMilliseconds(sleepMs);
            }
            while (static_cast<double>((TETimePoint::Now() - currentTime).AsMillisecondsF()) < targetFrameMs)
            {
                TEYieldThread();
            }
        }

        TE_PROFILE_FRAME_END();
    }

    TE_CORE_INFO("Application Run ended. Cleaning up subsystems...");

    // 1. Shut down dedicated worker threads and pools FIRST (flushes pending render/widget/audio jobs before
    // subsystems are destroyed)
    TaskSystem::ShutdownWidgetThread();
    TaskSystem::ShutdownRenderThread();
    TaskSystem::ShutdownAudioThread();
    TaskSystem::ShutdownPhysicsThread();
    TaskSystem::ShutdownAllPools();

    // Flush & finalize active video recording deterministically before tearing down engine subsystems
    if (m_VideoRecorder)
    {
        m_VideoRecorder->Stop();
        m_VideoRecorder.reset();
    }
    m_RecordPixels.Clear();

    // Destroy all secondary OS viewports cleanly before detaching screens and tearing down RHI
#ifdef TE_EDITOR
    TimeGUI::DestroyAllSecondaryViewports();
#endif

    // 2. Detach & release all active screens WHILE plugin DLLs and GPU context are still resident in memory
    AppWorld::Get().ClearScreens();
#ifdef TE_EDITOR
    m_TimeGUILayer.reset();
#endif

    // 3. Release registered asset editors and world-owned editor resources (including GPU icon atlas)
    AssetEditorRegistry::Clear();
#ifdef TE_EDITOR
    EditorWorld::ShutdownResources();
#endif

    // 4. Shut down shortcuts after screens and asset editors are detached
    ShortcutManager::Shutdown();

    // 5. Release asset prototypes while plugin DLL code is still loaded in memory
    AssetManager::Shutdown();

    // 6. Cleanly shut down world-owned runtime resources, release cached GPU materials/viewports, clear static
    // registries, and unload plugin DLLs
    Timer::Shutdown();
    AppWorld::Get().ShutdownResources();
    TENestedViewportManager::Get().Clear();
    TERenderTargetPool::Get().Clear();
    MaterialLibrary::Clear();
    ShaderLibrary::ClearCache();
    AnimationSubsystem::Get().Shutdown();
    SystemScheduler::ShutdownPools();
    TScriptInterpreter::ShutdownParallelPool();
    PluginManager::Shutdown();
    TEReflectionRegistry::Get().Clear();
    AudioEngine::Shutdown();

    // 7. Release any remaining GPU buffers and shaders before destroying the graphics context
    TENestedViewportManager::Get().Clear();
    TERenderTargetPool::Get().Clear();
    MaterialLibrary::Clear();
    ShaderLibrary::ClearCache();
    m_VertexBuffer.reset();
    m_VertexArray.reset();
    m_IndexBuffer.reset();
    m_Shader.reset();

    // 8. Shut down RHI graphics backend while window HWND is still valid (avoids DX11/DXGI DllMain teardown deadlock)
    RenderCommand::DestroyAllSecondarySwapChains();
    RenderCommand::Shutdown();

    // 9. Shut down Math subsystem
    MathEngine::Get().Shutdown();

    // 10. Destroy window and terminate windowing backend
    RendererContext::SetNativeWindow(nullptr);
    m_Window.reset();
    IWindow::Terminate();
}

void Application::PushScreen(AppScreenComponent screen)
{
    AppWorld::Get().PushScreen(TEMove(screen));
#ifdef TE_EDITOR
    TimeGUI::RequestRedraw();
#endif
}

bool Application::PopScreen(const TEString &id)
{
    const bool popped = AppWorld::Get().PopScreen(id);
#ifdef TE_EDITOR
    if (popped)
        TimeGUI::RequestRedraw();
#endif
    return popped;
}

void Application::QueueAddScreen(AppScreenComponent screen) { AppWorld::Get().QueueAddScreen(TEMove(screen)); }

void Application::QueueRemoveScreen(const TEString &id) { AppWorld::Get().QueueRemoveScreen(id); }

bool Application::PushRegisteredScreen(const TEString &id)
{
    const bool pushed = AppWorld::Get().PushRegisteredScreen(id);
#ifdef TE_EDITOR
    if (pushed)
        TimeGUI::RequestRedraw();
#endif
    return pushed;
}

bool Application::QueueRegisteredScreen(const TEString &id) { return AppWorld::Get().QueueRegisteredScreen(id); }
