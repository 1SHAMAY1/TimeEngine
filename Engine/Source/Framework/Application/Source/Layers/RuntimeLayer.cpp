#include "PreRequisites.h"
#include "Layers/RuntimeLayer.hpp"
#include "Application.hpp"
#include "SceneManager.hpp"
#include "InputSystem.hpp"
#include "InputRouter.hpp"
#include "ClientUINavigationProcessor.hpp"
#include "KeyCodes.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "PlayerCameraComponent.hpp"
#include "SceneSerializer.hpp"
#include "TransformComponent.hpp"
#include "RenderCommand.hpp"
#include "MathUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "CollisionTypes.hpp"

RuntimeLayer::RuntimeLayer(const TEString &scenePath, const TEString &name) : Layer(name), m_ScenePath(scenePath) {}

RuntimeLayer::~RuntimeLayer() {}

void RuntimeLayer::OnAttach()
{
    TE_CORE_INFO("RuntimeLayer::OnAttach initializing standalone runtime...");
    TECollisionDebug::bIsRuntimePlaying = true;

    // Determine scene to load
    TEString targetScene = m_ScenePath;
    if (targetScene.IsEmpty() && Project::GetActive())
    {
        targetScene = Project::GetActiveConfig().StartScene;
        if (!targetScene.IsEmpty() && !targetScene.IsAbsolute())
        {
            targetScene = Project::GetAssetDirectory() / targetScene;
        }
    }

    if (!targetScene.IsEmpty() && TEFileSystem::Exists(targetScene))
    {
        TE_CORE_INFO("RuntimeLayer loading scene: {0}", targetScene);
        m_ActiveScene = CreateRef<Scene>();
        SceneSerializer serializer(m_ActiveScene);
        if (serializer.Deserialize(targetScene))
        {
            SceneManager::Get().SetActiveScene(m_ActiveScene);
            TE_CORE_INFO("RuntimeLayer scene loaded successfully.");
        }
        else
        {
            TE_CORE_ERROR("RuntimeLayer failed to deserialize scene: {0}", targetScene);
        }
    }

    auto activeScene = SceneManager::Get().GetActiveScene();
    if (activeScene && !activeScene->IsRuntimeRunning())
    {
        activeScene->OnRuntimeStart();
    }

    // Standalone runtime: register Client UI navigation and capture full window as gameplay surface
    InputRouter &router = InputRouter::Get();
    router.RegisterProcessor(CreateRef<ClientUINavigationProcessor>());
    Application &app = Application::Get();
    InputSurface surface;
    surface.Min = {0.0f, 0.0f};
    surface.Size = {static_cast<float>(app.GetWindow().GetWidth()), static_cast<float>(app.GetWindow().GetHeight())};
    surface.IsHovered = true;
    surface.IsFocused = true;
    surface.IsGameplayActive = true;
    surface.IsCaptured = true;
    router.SetActiveSurface(surface);

    TE_CORE_INFO("RuntimeLayer::OnAttach finished.");
}

void RuntimeLayer::OnDetach()
{
    TE_CORE_INFO("RuntimeLayer::OnDetach shutting down scene runtime...");
    auto activeScene = SceneManager::Get().GetActiveScene();
    if (activeScene && activeScene->IsRuntimeRunning())
    {
        activeScene->OnRuntimeStop();
    }
    InputRouter::Get().UnregisterProcessor("ClientUINavigationProcessor");
    InputRouter::Get().ReleaseSurfaceCapture();
    m_Renderer2D = nullptr;
}

void RuntimeLayer::OnUpdate(Timestep ts)
{
    float dt = ts.GetSeconds();
    if (dt > 0.05f)
        dt = 0.05f;
    if (dt <= 0.0f)
        dt = 1.0f / 60.0f;

    // 1. Begin InputRouter frame & publish full-window gameplay surface
    InputRouter &router = InputRouter::Get();
    router.BeginFrame();
    Application &app = Application::Get();
    InputSurface surface = router.GetActiveSurface();
    surface.Min = {0.0f, 0.0f};
    surface.Size = {static_cast<float>(app.GetWindow().GetWidth()), static_cast<float>(app.GetWindow().GetHeight())};
    surface.IsGameplayActive = true;
    surface.IsCaptured = true;
    router.SetActiveSurface(surface);
    router.Tick(dt);

    // 2. Tick Active Scene Logic, InputSystem, Physics & Viewport UI Widgets
    auto activeScene = SceneManager::Get().GetActiveScene();
    if (activeScene && activeScene->IsRuntimeRunning())
    {
        activeScene->OnUpdateRuntime(dt);
    }
}

void RuntimeLayer::OnExtractRenderWorld()
{
    auto activeScene = SceneManager::Get().GetActiveScene();
    if (!activeScene)
        return;

    Application &app = Application::Get();
    uint32_t width = app.GetWindow().GetWidth();
    uint32_t height = app.GetWindow().GetHeight();
    activeScene->ExtractRenderFrame(width, height);
}

void RuntimeLayer::OnRender()
{
    auto activeScene = SceneManager::Get().GetActiveScene();
    if (!activeScene)
        return;

    if (!m_Renderer2D)
        m_Renderer2D = Renderer2D::Create();

    if (!m_Renderer2D)
        return;

    Application &app = Application::Get();
    uint32_t width = app.GetWindow().GetWidth();
    uint32_t height = app.GetWindow().GetHeight();

    activeScene->OnRenderRuntime(m_Renderer2D.get(), width, height);
}

void RuntimeLayer::OnTimeGUIRender()
{
    // Minimal or no UI in standalone runtime mode
}

void RuntimeLayer::OnEvent(Event &event)
{
    if (InputRouter::Get().DispatchEvent(event))
        return;

    EventDispatcher dispatcher(event);
    dispatcher.Dispatch<WindowResizeEvent>(
        [](WindowResizeEvent &e)
        {
            RenderCommand::SetViewport(0, 0, e.GetWidth(), e.GetHeight());
            return false;
        });

    dispatcher.Dispatch<KeyPressedEvent>(
        [](KeyPressedEvent &e)
        {
            if (e.GetKeyCode() == Key::Escape)
            {
                // Optional: ESC in standalone could exit or open pause menu
            }
            return false;
        });
}
