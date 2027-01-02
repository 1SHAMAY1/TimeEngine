#include "PreRequisites.h"
#include "Layers/RuntimeLayer.hpp"
#include "Application.hpp"
#include "SceneManager.hpp"
#include "InputRouting.hpp"
#include "KeyCodes.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "PlayerCameraComponent.hpp"
#include "SceneSerializer.hpp"
#include "TransformComponent.hpp"
#include "RenderCommand.hpp"
#include "MathUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeHUD.hpp"
#include "UI/UISystems.hpp"
#include "CollisionTypes.hpp"

RuntimeLayer::RuntimeLayer(const TEString &scenePath, const TEString &name) : m_Name(name), m_ScenePath(scenePath) {}

RuntimeLayer::~RuntimeLayer() {}

AppScreenComponent RuntimeLayer::BuildScreen(TERef<RuntimeLayer> self)
{
    if (!self)
        self = CreateRef<RuntimeLayer>();

    AppScreenComponent screen;
    screen.Id = "RuntimeLayer";
    screen.Priority = 20;
    screen.OnAttachFn = [self]() { self->OnAttach(); };
    screen.OnDetachFn = [self]() { self->OnDetach(); };
    screen.OnUpdateFn = [self](Timestep ts) { self->OnUpdate(ts); };
    screen.OnExtractRenderWorldFn = [self]() { self->OnExtractRenderWorld(); };
    screen.OnRenderFn = [self]() { self->OnRender(); };
    screen.OnTimeGUIRenderFn = [self]() { self->OnTimeGUIRender(); };
    screen.OnEventFn = [self](Event &e) { self->OnEvent(e); };
    return screen;
}

TE_REGISTER_APP_SCREEN(RuntimeLayer, "RuntimeLayer", []() { return RuntimeLayer::BuildScreen(); })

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
    TimeHUDNav::RegisterInputProcessor();
    Application &app = Application::Get();
    InputSurface surface;
    surface.Min = {0.0f, 0.0f};
    surface.Size = {static_cast<float>(app.GetWindow().GetWidth()), static_cast<float>(app.GetWindow().GetHeight())};
    surface.IsHovered = true;
    surface.IsFocused = true;
    surface.IsGameplayActive = true;
    surface.IsCaptured = true;
    InputRouting::SetActiveSurface(surface);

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
    TimeHUDNav::UnregisterInputProcessor();
    InputRouting::ReleaseSurfaceCapture();
    m_Renderer2D = nullptr;
}

void RuntimeLayer::OnUpdate(Timestep ts)
{
    float dt = ts.GetSeconds();
    if (dt > 0.05f)
        dt = 0.05f;
    if (dt <= 0.0f)
        dt = 1.0f / 60.0f;

    // 1. Begin InputRouting frame & publish full-window gameplay surface
    InputRouting::BeginFrame();
    Application &app = Application::Get();
    InputSurface surface = InputRouting::GetActiveSurface();
    surface.Min = {0.0f, 0.0f};
    surface.Size = {static_cast<float>(app.GetWindow().GetWidth()), static_cast<float>(app.GetWindow().GetHeight())};
    surface.IsGameplayActive = true;
    surface.IsCaptured = true;
    InputRouting::SetActiveSurface(surface);
    InputRouting::Tick(dt);

    // 2. Tick Active Scene Logic, InputRouting, Physics & Viewport UI Widgets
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
    auto activeScene = SceneManager::Get().GetActiveScene();
    const UIRect vp = TimeHUD::GetViewportRect();
    if (activeScene)
        UISystemPipeline::Render(*activeScene, vp);
}

void RuntimeLayer::OnEvent(Event &event)
{
    if (InputRouting::DispatchEvent(event))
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
