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

    while (m_Running)
    {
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
        m_Window->OnUpdate();

#ifdef TE_EDITOR
        TimeGUI::PrepareGLFWFrame();
        // Enforce single source of truth for UI delta time using engine's unscaled frame time
        float uiDeltaTime = timestep.GetSeconds();
        TimeGUI::GetIO().DeltaTime = uiDeltaTime > 0.0f ? uiDeltaTime : (1.0f / 60.0f);
#endif

        auto gameStartTime = TETimePoint::Now();
        if (m_Game)
        {
            m_Game->OnGameUpdate(timestep.GetSeconds());
        }
        OnUpdate(timestep);
        AudioEngine::OnUpdate(timestep.GetSeconds());
        for (Layer *layer : m_LayerStack)
        {
            if (layer)
                layer->OnUpdate(timestep);
        }
        auto gameEndTime = TETimePoint::Now();
        if (profiler)
        {
            float gameDurationMs = (gameEndTime - gameStartTime).AsMillisecondsF();
            profiler->RecordGameTime(gameDurationMs);
        }

        void *drawData = nullptr;

#ifdef TE_EDITOR
        // 2. Stage 1: UI Generation on Dedicated Widget Thread
        TaskSystem::SubmitWidgetFrame(
            [this, &drawData, profiler]()
            {
                auto uiStartTime = TETimePoint::Now();
                m_TimeGUILayer->Begin();
                for (Layer *layer : m_LayerStack)
                {
                    if (layer)
                        layer->OnTimeGUIRender();
                }
                drawData = m_TimeGUILayer->End();
                auto uiEndTime = TETimePoint::Now();
                if (profiler)
                {
                    float uiDurationMs = (uiEndTime - uiStartTime).AsMillisecondsF();
                    profiler->RecordUITime(uiDurationMs);
                }
            });
        TaskSystem::WaitWidgetFrame(); // Wait for Widget Thread to finish generating draw data
#endif

        // 3. Stage 2: GPU Rasterization on Dedicated Render Thread
        uint32_t winW = m_Window ? m_Window->GetWidth() : 1280;
        uint32_t winH = m_Window ? m_Window->GetHeight() : 720;

        TaskSystem::SubmitRenderFrame(
            [this, drawData, winW, winH, profiler]()
            {
                auto renderStartTime = TETimePoint::Now();
                RenderCommand::SetViewport(0, 0, winW, winH);
                RenderCommand::SetClearColor(TEColor::Black());
                RenderCommand::Clear();

                // 1. Custom Game Render Hook (if any)
                if (m_Game)
                {
                    m_Game->OnGameRender();
                }

                // 2. Execute layer scene render passes (framebuffers, Renderer2D, RuntimeLayer, lights, etc.)
                for (Layer *layer : m_LayerStack)
                {
                    if (layer)
                        layer->OnRender();
                }

#ifdef TE_EDITOR
                if (drawData)
                    TimeGUI::RenderDrawData(drawData);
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
                        GraphicsAPI api = RendererContext::GetAPI();
                        if (api == GraphicsAPI::OpenGL || api == GraphicsAPI::OpenGLES)
                        {
                            const size_t rowBytes = static_cast<size_t>(fbW) * 4u;
                            TEArray<uint8_t> tmpRow;
                            tmpRow.Resize(rowBytes);
                            for (int y = 0; y < fbH / 2; ++y)
                            {
                                const size_t topOff = static_cast<size_t>(y) * rowBytes;
                                const size_t botOff = static_cast<size_t>(fbH - 1 - y) * rowBytes;
                                memcpy(tmpRow.Data(), pixels.Data() + topOff, rowBytes);
                                memcpy(pixels.Data() + topOff, pixels.Data() + botOff, rowBytes);
                                memcpy(pixels.Data() + botOff, tmpRow.Data(), rowBytes);
                            }
                        }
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
                        GraphicsAPI api = RendererContext::GetAPI();
                        if (api == GraphicsAPI::OpenGL || api == GraphicsAPI::OpenGLES)
                        {
                            const size_t rowBytes = static_cast<size_t>(fbW) * 4u;
                            TEArray<uint8_t> tmpRow;
                            tmpRow.Resize(rowBytes);
                            for (int y = 0; y < fbH / 2; ++y)
                            {
                                const size_t topOff = static_cast<size_t>(y) * rowBytes;
                                const size_t botOff = static_cast<size_t>(fbH - 1 - y) * rowBytes;
                                memcpy(tmpRow.Data(), pixels.Data() + topOff, rowBytes);
                                memcpy(pixels.Data() + topOff, pixels.Data() + botOff, rowBytes);
                                memcpy(pixels.Data() + botOff, tmpRow.Data(), rowBytes);
                            }
                        }
                        if (AssetManager::ExportImagePNG(m_CaptureUIPath, fbW, fbH, 4, pixels.Data()))
                            TE_CORE_INFO("Headless UI capture saved: {0} ({1}x{2})", m_CaptureUIPath.c_str(), fbW, fbH);
                        else
                            TE_CORE_ERROR("Headless UI capture failed to write: {0}", m_CaptureUIPath.c_str());
                    }
                    m_Running = false;
                }
                if (!m_RecordOutputPath.IsEmpty())
                {
                    static TEScope<VideoRecorder> s_VideoRecorder;
                    static TEArray<uint8_t> s_RecordPixels;
                    static TEArray<uint8_t> s_RecordTmpRow;
                    int fbW = static_cast<int>(m_Window ? m_Window->GetWidth() : 0);
                    int fbH = static_cast<int>(m_Window ? m_Window->GetHeight() : 0);
                    if (fbW > 0 && fbH > 0)
                    {
                        if (!s_VideoRecorder)
                        {
                            VideoRecordConfig recConfig;
                            recConfig.OutputPath = m_RecordOutputPath;
                            recConfig.Width = static_cast<uint32>(fbW);
                            recConfig.Height = static_cast<uint32>(fbH);
                            recConfig.TargetFps = m_RecordFps;
                            s_VideoRecorder = CreateScope<VideoRecorder>();
                            s_VideoRecorder->Start(recConfig);
                        }
                        if (s_VideoRecorder->IsRecording())
                        {
                            const size_t rowBytes = static_cast<size_t>(fbW) * 4u;
                            const size_t totalBytes = rowBytes * static_cast<size_t>(fbH);
                            if (s_RecordPixels.Size() < totalBytes)
                                s_RecordPixels.Resize(totalBytes);
                            RenderCommand::ReadPixelsRGBA(0, 0, fbW, fbH, s_RecordPixels.Data());
                            GraphicsAPI api = RendererContext::GetAPI();
                            if (api == GraphicsAPI::OpenGL || api == GraphicsAPI::OpenGLES)
                            {
                                if (s_RecordTmpRow.Size() < rowBytes)
                                    s_RecordTmpRow.Resize(rowBytes);
                                for (int y = 0; y < fbH / 2; ++y)
                                {
                                    const size_t topOff = static_cast<size_t>(y) * rowBytes;
                                    const size_t botOff = static_cast<size_t>(fbH - 1 - y) * rowBytes;
                                    memcpy(s_RecordTmpRow.Data(), s_RecordPixels.Data() + topOff, rowBytes);
                                    memcpy(s_RecordPixels.Data() + topOff, s_RecordPixels.Data() + botOff, rowBytes);
                                    memcpy(s_RecordPixels.Data() + botOff, s_RecordTmpRow.Data(), rowBytes);
                                }
                            }
                            s_VideoRecorder->SubmitFrame(s_RecordPixels.Data(), static_cast<uint32>(fbW),
                                                         static_cast<uint32>(fbH), static_cast<uint32>(rowBytes));
                        }
                    }
                }
                if (m_QuitAfterFrames > 0 && ++m_TotalFramesRendered >= m_QuitAfterFrames)
                {
                    m_Running = false;
                }
                RenderCommand::Present();
                auto renderEndTime = TETimePoint::Now();
                if (profiler)
                {
                    float renderDurationMs = (renderEndTime - renderStartTime).AsMillisecondsF();
                    profiler->RecordRenderTime(renderDurationMs);
                }
            });
        TaskSystem::WaitRenderFrame(); // Wait for Render Thread before next frame starts

        // Show window once the first frame has been rendered and presented
        if (m_Window && !m_Window->IsVisible() && !m_IsHeadlessCapture)
            m_Window->ShowWindow();

        // 4. Stage 3: Deferred layer modifications
        m_LayerStack.ProcessDeferredRemovals();
        ProcessDeferredAdditions();
    }

    TE_CORE_INFO("Application Run ended. Cleaning up subsystems...");

    // 1. Shut down dedicated worker threads FIRST (flushes pending render/widget/audio jobs before subsystems are
    // destroyed)
    TaskSystem::ShutdownWidgetThread();
    TaskSystem::ShutdownRenderThread();
    TaskSystem::ShutdownAudioThread();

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
