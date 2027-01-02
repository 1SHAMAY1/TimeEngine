#include "PreRequisites.h"
#include "Layers/EditorLayer.hpp"
#include "Application.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "KeyCodes.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "Project/ProjectSerializer.hpp"
#include "ComponentRegistry.hpp"
#include "GameManager.hpp"
#include "SceneManager.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "TilemapComponent.hpp"
#include "PlayerCameraComponent.hpp"
#include "AmbientLightComponent.hpp"
#include "Settings/EngineSettings.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "Editor/Settings/ProjectPerformanceSettings.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/Panels/ContentBrowserPanel.hpp"
#include "Editor/Panels/ViewportPanel.hpp"
#include "EditorLayoutManager.hpp"
#include "EditorUtils.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/UICaptureSystem.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUIScopes.hpp"
#include "Input.hpp"
#include "InputRouting.hpp"
#include "TimeHUD.hpp"
#include "ShortcutManager.hpp"
#include "Framebuffer.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "TEColor.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "Time/Instrumentor.hpp"
#include "CollisionTypes.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "LocalHistoryManager.hpp"
#include "VCSManager.hpp"

#ifndef TE_BIND_EVENT_FN
#define TE_BIND_EVENT_FN(fn)                                                                                           \
    [this](auto &&...args) -> decltype(auto) { return this->fn(TEForward<decltype(args)>(args)...); }
#endif

static EditorLayer *s_ActiveEditorLayer = nullptr;

EditorLayer *EditorLayer::GetActive() { return s_ActiveEditorLayer; }

const TEArray<EditorModeComponent> &EditorLayer::GetGlobalModes() { return EditorWorld::GetModes(); }

void EditorLayer::SetGlobalActiveMode(const TEString &name) { EditorWorld::SetActiveMode(name); }

EditorModeComponent *EditorLayer::GetGlobalActiveMode() { return EditorWorld::GetActiveMode(); }

EShadingMode EditorLayer::GetShadingMode() const
{
    if (GeneralEngineSettings::Get().IsShowWireframeEnabled())
        return EShadingMode::Wireframe;
    return (m_ShadingMode == EShadingMode::Wireframe) ? EShadingMode::Lit : m_ShadingMode;
}

void EditorLayer::SetShadingMode(EShadingMode mode)
{
    m_ShadingMode = mode;
    const bool wireframe = (mode == EShadingMode::Wireframe);
    GeneralEngineSettings::Get().SetShowWireframe(wireframe);
    ProjectPerformanceConfig::Get().ShowWireframe = wireframe;
}

EditorLayer::EditorLayer(const TEString &startScene, const TEString &name) : m_StartScenePath(startScene)
{
    (void)name;
}

EditorLayer::~EditorLayer() {}

AppScreenComponent EditorLayer::BuildScreen(TERef<EditorLayer> self)
{
    if (!self)
        self = CreateRef<EditorLayer>();

    AppScreenComponent screen;
    screen.Id = "EditorLayer";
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

TE_REGISTER_APP_SCREEN(EditorLayer, "EditorLayer", []() { return EditorLayer::BuildScreen(); })

void EditorLayer::SetActiveScene(TERef<Scene> scene)
{
    const bool sceneChanged = (m_ActiveScene != scene);
    ClearSelection();
    m_HoveredEntity = Entity();
    m_ActiveScene = scene;
    SceneManager::Get().SetActiveScene(scene);
    if (sceneChanged && m_SceneState == SceneState::Edit)
        EditorWorld::GetUndoHistory().Clear();
}

void EditorLayer::PruneInvalidSelection()
{
    if (!m_ActiveScene)
    {
        ClearSelection();
        m_HoveredEntity = Entity();
        return;
    }

    auto &em = m_ActiveScene->GetEntityManager();
    TEArray<Entity> invalid;
    for (const Entity &e : m_SelectedEntities)
    {
        if (!em.IsValid(e.GetID()))
            invalid.Add(e);
    }
    for (size_t i = 0; i < invalid.Num(); ++i)
        m_SelectedEntities.Remove(invalid[i]);

    if (m_HoveredEntity.IsValid() && !em.IsValid(m_HoveredEntity.GetID()))
        m_HoveredEntity = Entity();
}

bool EditorLayer::ReloadSceneFromDisk(const TEString &filePath)
{
    if (filePath.IsEmpty() || !TEFileSystem::Exists(filePath))
        return false;

    auto reloaded = CreateRef<Scene>();
    SceneSerializer serializer(reloaded);
    if (!serializer.Deserialize(filePath))
        return false;

    reloaded->SetName(filePath.GetStem());
    reloaded->SetAssetPath(filePath);
    reloaded->MarkDirty(false);
    reloaded->RegisterAsSavable();
    EditorWorld::SetActiveSavableId("ActiveScene");
    SetActiveScene(reloaded);
    TE_CORE_INFO("Reloaded scene from disk after VCS restore: {0}", filePath);
    return true;
}

void EditorLayer::OnAttach()
{
    s_ActiveEditorLayer = this;
    TE_CORE_INFO("EditorLayer::OnAttach processing...");

    // Apply clean modern editor theme & reserve top MenuBar + Toolbar chrome strip for floating windows
    EditorUtils::SetEditorThemeColors();
    TimeGUI::SetFloatingWindowMinY(68.0f);
    UIIconAtlas::Get().Initialize();

    // Initialize Asset System
    AssetManager::Init();
    AssetEditorRegistry::Init();
    TEString projectDir = Project::GetProjectDirectory();
    TEString registryPath = projectDir / "Assets.teregistry";
    if (TEFileSystem::Exists(registryPath))
        AssetRegistry::Load(registryPath);

    // Recursively auto-import raw source files across the entire project Assets/ folder on startup
    ContentBrowserPanel::AutoImportDirectory(Project::GetAssetDirectory(), true);

    // Initialize Persistent Workspace Docking Layout
    EditorLayoutManager::Get().Init(projectDir / "Config");

    // Initialize Version Control Subsystem & automatic periodic shadow snapshots
    VCSManager::Get().Init(projectDir);
    LocalHistoryManager::Get().SetAutoSnapshotCallback(
        []()
        {
            const auto &savables = EditorWorld::GetSavables();
            for (size_t i = 0; i < savables.Num(); ++i)
            {
                if (!savables[i].Path.IsEmpty())
                {
                    LocalHistoryManager::Get().CreateSnapshot(savables[i].Path, ESnapshotTrigger::AutoInterval,
                                                              "Auto snapshot: " + (savables[i].DisplayName.IsEmpty()
                                                                                       ? savables[i].Path
                                                                                       : savables[i].DisplayName));
                }
            }
        });

    // Register OS shell file association for .teproj
    TEString exePath = PlatformUtils::GetExecutablePath();
    if (!exePath.empty())
    {
        PlatformUtils::RegisterFileAssociation(".teproj", "TimeEngine.Project", exePath, "TimeEngine Project File");
    }

    TEString startScenePath = "";
    if (!m_StartScenePath.empty() && TEFileSystem::Exists(m_StartScenePath))
    {
        startScenePath = m_StartScenePath;
    }
    else if (Project::GetActive())
    {
        TEString relStartScene = Project::GetActiveConfig().StartScene;
        if (!relStartScene.empty())
        {
            if (relStartScene.IsAbsolute())
                startScenePath = relStartScene;
            else
                startScenePath = Project::GetProjectDirectory() / relStartScene;
        }

        // If StartScene not found or empty, ensure Assets/Scenes/MainScene.teasset exists
        if (startScenePath.empty() || !TEFileSystem::Exists(startScenePath))
        {
            TEString scenesDir = Project::GetAssetDirectory() / "Scenes";
            if (!TEFileSystem::Exists(scenesDir))
                TEFileSystem::CreateDirectories(scenesDir);

            TEString mainScenePath = scenesDir / "MainScene.teasset";
            if (!TEFileSystem::Exists(mainScenePath))
            {
                auto defaultMain = CreateRef<Scene>();
                defaultMain->SetName("MainScene");
                defaultMain->SetAssetPath(mainScenePath);
                defaultMain->CreateEntity("Main Camera");
                SceneSerializer serializer(defaultMain);
                serializer.Serialize(mainScenePath);
            }

            Project::GetActiveConfig().StartScene = "Assets/Scenes/MainScene.teasset";
            TEString projFile = Project::GetProjectDirectory() / (Project::GetActiveConfig().Name + ".teproj");
            Project::SaveActive(projFile);
            startScenePath = mainScenePath;
        }
    }

    m_ActiveScene = CreateRef<Scene>();
    if (!startScenePath.empty() && TEFileSystem::Exists(startScenePath))
    {
        SceneSerializer serializer(m_ActiveScene);
        if (serializer.Deserialize(startScenePath))
        {
            m_ActiveScene->SetName(startScenePath.GetStem());
            m_ActiveScene->SetAssetPath(startScenePath);
            m_ActiveScene->MarkDirty(false);
            m_ActiveScene->RegisterAsSavable();
            TE_CORE_INFO("Loaded Startup Scene: %s", startScenePath.c_str());
        }
    }
    SceneManager::Get().SetActiveScene(m_ActiveScene);

    // Modes self-register decentralized via TE_REGISTER_EDITOR_MODE_DESC
    EditorWorld::SetActiveMode("Selection Mode");

    // Connect universal shortcut listener
    ShortcutManager::AddListener("EditorLayer", [this](const TEString &shortcutId) { return OnShortcut(shortcutId); });

    if (Application::HasInstance())
    {
        TEWeakRef<EditorLayer> weakSelf = GetShared();
        Application::Get().SetViewportReadbackProvider(
            [weakSelf](TEArray<uint8> &outRGBA, uint32_t &outW, uint32_t &outH) -> bool
            {
                TERef<EditorLayer> self = weakSelf.Lock();
                if (!self)
                    return false;
                return ViewportPanel::ReadViewportPixels(self, outRGBA, outW, outH);
            });
    }

    // Initialize decentralized InputRouting processors and POD ViewportClients
    TimeHUDNav::RegisterInputProcessor();
    EditorWorld::SetActiveViewportClient("EditorViewport");

    // Lock the main scene Viewport strictly to the main OS window (non-closable, non-tearable, fixed dock)
    TimeGUI::SetWindowPinnedToMainViewport("Viewport", true);
    TimeGUI::SetDockWindowFlags("Viewport",
                                UIWindowFlags::NoClose | UIWindowFlags::NoCollapse | UIWindowFlags::NoResize);

    // Secondary OS window close ('X'): never quit the main app — prompt Save if dirty, else close/re-dock cleanly
    TimeGUI::SetSecondaryViewportCloseCallback(
        [](UIViewportID /*vpId*/, const TEString &title) -> bool
        {
            const auto &tabs = EditorWorld::GetOpenAssetTabs();
            for (size_t i = 0; i < tabs.Num(); ++i)
            {
                const auto &tab = tabs[i];
                if (tab.Open && (tab.DockTitle == title || tab.Title == title))
                {
                    if (tab.Dirty)
                    {
                        EditorWorld::RequestSavePrompt(false);
                        return false;
                    }
                    AssetEditorRegistry::CloseAsset(tab.AssetPath);
                    return true;
                }
            }
            if (!title.IsEmpty() && EditorWorld::IsPanelOpen(title))
                EditorWorld::SetPanelOpen(title, false);
            return true;
        });

    PopulateOverlaysAndPanels();

    if (Application::Get().IsAutoPlayRequested())
    {
        TE_CORE_INFO("Auto-play (--play) requested: starting Play-in-Editor.");
        OnScenePlay();
    }

    TE_CORE_INFO("EditorLayer::OnAttach Finished.");
}

void EditorLayer::OnDetach()
{
    if (s_ActiveEditorLayer == this)
        s_ActiveEditorLayer = nullptr;
    if (Application::HasInstance())
        Application::Get().SetViewportReadbackProvider(nullptr);
    TimeGUI::SetSecondaryViewportCloseCallback(nullptr);
    TimeGUI::SetWindowPinnedToMainViewport("Viewport", false);
    TimeGUI::SetFloatingWindowMinY(0.0f);
    TE_CORE_INFO("EditorLayer::OnDetach processing...");
    ShortcutManager::RemoveListener("EditorLayer");
    EditorWorld::SetActiveViewportClient("");
    TimeHUDNav::UnregisterInputProcessor();
    InputRouting::ReleaseSurfaceCapture();

    // Cleanly release all savables and asset editor tabs before static deinitialization
    AssetEditorRegistry::Clear();
    EditorWorld::ClearSavables();
    UIIconAtlas::Get().Shutdown();

    // Release scenes and entities
    m_SelectedEntities.clear();
    m_HoveredEntity = Entity();
    SceneManager::Get().SetActiveScene(nullptr);
    m_ActiveScene = nullptr;
    m_EditorScene = nullptr;
    m_RuntimeScene = nullptr;

    // Shutdown VCS subsystem
    VCSManager::Get().Shutdown();

    // Release GPU framebuffers and renderer while OpenGL context is alive
    m_Framebuffer = nullptr;
    m_LightMapFramebuffer = nullptr;
    m_Renderer2D = nullptr;
}

void EditorLayer::OnUpdate(Timestep ts)
{
    if (m_RetiredRuntimeScene)
    {
        if (m_RetiredSceneFrames > 0)
            --m_RetiredSceneFrames;
        else
            m_RetiredRuntimeScene.reset();
    }
    if (m_PendingSceneStop)
    {
        m_PendingSceneStop = false;
        ExecuteSceneStop();
    }
    float dt = ts.GetSeconds();
    if (dt <= 0.0f || dt > 0.05f)
        dt = 0.016f; // Clamp / default

    InputRouting::BeginFrame();
    InputRouting::Tick(dt);

    if (InputRouting::CanEditorViewportReceiveInput())
    {
        UpdateCamera(dt);
        HandleViewportInput();
    }

    if (ViewportClientDesc *vc = EditorWorld::GetActiveViewportClient(); vc && vc->OnUpdateFn)
    {
        vc->OnUpdateFn(dt, InputRouting::GetActiveSurface());
    }

    // Tick universal auto-save
    EditorWorld::UpdateAutoSave(dt);

    // Tick version control subsystem
    VCSManager::Get().Tick(dt);

    // Scene Runtime Execution Update
    if ((m_SceneState == SceneState::Play || m_SceneState == SceneState::Simulate) && m_ActiveScene)
    {
        m_ActiveScene->OnUpdateRuntime(dt);
    }
    else if (m_SceneState == SceneState::Edit && m_ActiveScene)
    {
        m_ActiveScene->OnUpdateEditor(dt);
    }

    // Update Active Mode
    if (EditorModeComponent *activeMode = EditorWorld::GetActiveMode(); activeMode && activeMode->OnUpdateFn)
        activeMode->OnUpdateFn(dt);
}

void EditorLayer::OnExtractRenderWorld()
{
    TE_PROFILE_CATEGORY("Render", "EditorLayer::ExtractRenderWorld");
    if (!m_Framebuffer)
    {
        m_HasExtractedFrame = false;
        return;
    }

    const FramebufferSpecification &spec = m_Framebuffer->GetSpecification();
    float aspect = (spec.Height > 0) ? (float)spec.Width / (float)spec.Height : 1.0f;
    TEMatrix4 viewProj(1.0f);
    bool foundCamera = false;

    if (m_SceneState == SceneState::Play && m_ActiveScene)
    {
        auto &entityManager = m_ActiveScene->GetEntityManager();
        ComponentQuery<PlayerCameraComponent> camQuery(entityManager);
        camQuery.ForEach(
            [&](EntityID, PlayerCameraComponent &cam)
            {
                if (foundCamera)
                    return;
                TEVector2 camPos = cam.GetCalculatedCameraPosition();
                float orthoSize = cam.OrthographicSize > 0.0f ? cam.OrthographicSize : 5.0f;
                float halfWidth = orthoSize * aspect;
                float halfHeight = orthoSize;

                TEMatrix4 proj = TEMatrix4::Ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1000.0f, 1000.0f);
                TEMatrix4 view = TEMatrix4::Translate(TEMatrix4(1.0f), TEVector(-camPos.x, -camPos.y, 0.0f));
                viewProj = proj * view;
                foundCamera = true;
            });
    }

    if (!foundCamera)
    {
        float zoom = m_CameraZoom;
        TEMatrix4 projection = TEMatrix4::Ortho(-aspect * zoom, aspect * zoom, -zoom, zoom, -1.0f, 1.0f);
        TEMatrix4 view =
            TEMatrix4::Translate(TEMatrix4(1.0f), TEVector(-m_CameraPosition.x, -m_CameraPosition.y, 0.0f));
        viewProj = projection * view;
    }

    m_ExtractedViewProj = viewProj;
    if (m_ActiveScene)
    {
        m_RenderWorld.ExtractFrom(m_ActiveScene->GetEntityManager());
        m_RenderWorld.GetWriteFrame().ShadingMode = GetShadingMode();
        m_RenderWorld.SwapBuffers();
        m_HasExtractedFrame = true;
    }
    else
    {
        m_HasExtractedFrame = false;
    }
}

void EditorLayer::OnRender()
{
    // Safe to release last frame's retired framebuffer now: its RenderDrawData already executed.
    m_RetiredFramebuffer.Reset();

    if (!m_Framebuffer)
    {
        uint32_t initialW = (m_PendingViewportSize.x > 0.0f) ? (uint32_t)m_PendingViewportSize.x : 1280;
        uint32_t initialH = (m_PendingViewportSize.y > 0.0f) ? (uint32_t)m_PendingViewportSize.y : 720;
        FramebufferSpecification fbSpec;
        fbSpec.Width = initialW;
        fbSpec.Height = initialH;
        TERef<Framebuffer> newFB = Framebuffer::Create(fbSpec);
        newFB->Bind();
        newFB->Unbind();
        m_Framebuffer = newFB;
        m_LightMapFramebuffer = Framebuffer::Create(fbSpec);
        TimeGUI::RequestRedraw();
    }
    else if (m_PendingViewportSize.x > 0.0f && m_PendingViewportSize.y > 0.0f)
    {
        uint32_t targetW = (uint32_t)m_PendingViewportSize.x;
        uint32_t targetH = (uint32_t)m_PendingViewportSize.y;
        const FramebufferSpecification &spec = m_Framebuffer->GetSpecification();
        if (spec.Width != targetW || spec.Height != targetH)
        {
            // Allocate & initialize the new framebuffer before publishing it to the Widget thread
            // so ViewportPanel never observes a partially constructed or zero-texture attachment.
            FramebufferSpecification newSpec = spec;
            newSpec.Width = targetW;
            newSpec.Height = targetH;
            TERef<Framebuffer> newFB = Framebuffer::Create(newSpec);
            newFB->Bind();
            newFB->Unbind();
            m_RetiredFramebuffer = m_Framebuffer;
            m_Framebuffer = newFB;
            if (m_LightMapFramebuffer)
                m_LightMapFramebuffer->Resize(targetW, targetH);
            // Force TimeGUI to re-record drawData with the new framebuffer color attachment handle
            // before idle frame-skipping can replay a cached drawData referencing the retired texture.
            TimeGUI::RequestRedraw();
        }
    }

    if (!m_Renderer2D)
    {
        m_Renderer2D = Renderer2D::Create();
    }

    // Main Scene Pass — must run on the Dedicated Render Thread (context owner)
    TECollisionDebug::bIsRuntimePlaying = (m_SceneState != SceneState::Edit);
    if (m_Framebuffer)
    {
        m_Framebuffer->Bind();
        RenderCommand::SetClearColor(TEColor::Black());
        RenderCommand::Clear();

        if (m_Renderer2D)
        {
            if (!m_HasExtractedFrame)
            {
                OnExtractRenderWorld();
            }

            m_Renderer2D->BeginFrame(reinterpret_cast<const TEMatrix4 &>(m_ExtractedViewProj));

            // Scene Rendering via pre-extracted double-buffered RenderWorld (immutable on RenderThread)
            const bool useWireframe =
                m_HasExtractedFrame && (m_RenderWorld.GetReadFrame().ShadingMode == EShadingMode::Wireframe);
            RenderCommand::SetWireframe(useWireframe);
            if (m_HasExtractedFrame)
            {
                m_Renderer2D->SubmitRenderWorld(m_RenderWorld.GetReadFrame());
            }

            m_Renderer2D->EndFrame();
            if (useWireframe)
                RenderCommand::SetWireframe(false);
        }

        m_Framebuffer->Unbind();
    }

    // Render offscreen viewports for any open Asset Editors on the Dedicated Render Thread
    AssetEditorRegistry::OnRender();
}

bool EditorLayer::OnWindowClose(WindowCloseEvent &e)
{
    if (EditorWorld::HasUnsavedChanges())
    {
        EditorWorld::RequestSavePrompt(true);
        return true;
    }
    return false;
}

void EditorLayer::OnEvent(Event &event)
{
    EventDispatcher dispatcher(event);
    dispatcher.Dispatch<WindowCloseEvent>(TE_BIND_EVENT_FN(EditorLayer::OnWindowClose));
    if (event.Handled())
        return;

    // Route through decentralized priority-ordered InputRouting
    if (InputRouting::DispatchEvent(event))
        return;

    // Escape fallback releases PIE viewport capture if Client UI didn't consume it
    if (InputRouting::GetActiveSurface().IsGameplayActive && InputRouting::IsSurfaceCaptured())
    {
        dispatcher.Dispatch<KeyPressedEvent>(
            [&](KeyPressedEvent &e)
            {
                if (!e.IsRepeat() && e.GetKeyCode() == Key::Escape)
                {
                    InputRouting::ReleaseSurfaceCapture();
                    return true;
                }
                return false;
            });
        return;
    }

    dispatcher.Dispatch<KeyPressedEvent>(TE_BIND_EVENT_FN(EditorLayer::OnKeyPressed));
    dispatcher.Dispatch<MouseButtonPressedEvent>(TE_BIND_EVENT_FN(EditorLayer::OnMouseButtonPressed));
    dispatcher.Dispatch<MouseScrolledEvent>(TE_BIND_EVENT_FN(EditorLayer::OnMouseScrolled));
}

void EditorLayer::OnTimeGUIRender()
{
    static bool dockspaceOpen = true;
    const TEVector2 displaySize = TimeGUI::GetDisplaySize();
    WindowConfig wcfg;
    wcfg.Open = &dockspaceOpen;
    wcfg.Pos = TEVector2(0.0f, 0.0f);
    wcfg.Size = displaySize;
    wcfg.NoTitleBar = true;
    wcfg.Collapsible = false;
    wcfg.Dockable = false;
    wcfg.PassthroughBackground = true;
    ScopedWindow dockWin{"DockSpace Demo", wcfg};
    if (!dockWin)
        return;

    const float topChromeH = 68.0f;
    const TEVector2 dockOrigin(0.0f, topChromeH);
    const TEVector2 dockSize(displaySize.x, Max(64.0f, displaySize.y - topChromeH));
    const uint32_t dockspace_id = TimeGUI::DockSpace("MyDockSpace", dockSize, dockOrigin);
    EditorDockStateComponent &dockState = EditorWorld::GetDockState();
    dockState.RootDockSpaceId = dockspace_id;
    dockState.LastViewportSize = displaySize;

    if (EditorLayoutManager::Get().NeedsDefaultRebuild())
    {
        EditorLayoutManager::Get().BuildDefaultTopology(dockspace_id);
        TimeGUI::RequestRedraw();
        return;
    }
    if (dockState.MainDockNodeId == 0u)
        EditorLayoutManager::Get().SyncDockStateFromLoadedLayout();

    // Render active mode via pure-ECS EditorWorld descriptor
    EditorModeComponent *activeMode = EditorWorld::GetActiveMode();
    if (activeMode && activeMode->OnTimeGUIRenderFn)
        activeMode->OnTimeGUIRenderFn();

    // Render decentralized pure-ECS EditorWorld panels and overlays
    EditorPanelSystem::RenderPanels(GetShared());

    // Render open Asset Editor tabs & asset modals via unified EditorWorld descriptor catalog
    {
        TE_PROFILE_CATEGORY("UI", "AssetEditorRegistry");
        AssetEditorRegistry::OnTimeGUIRender();
    }

    EditorPanelSystem::RenderOverlays();

    // Render top Toolbar and MenuBar in the reserved top chrome strip, then top-most modals above everything
    EditorBarSystem::RenderToolbar();
    TimeGUI::BeginOverlay(TEVector2(0.0f, 0.0f), displaySize.x, 0.0f, false);
    EditorBarSystem::RenderMenuBar();
    TimeGUI::EndOverlay();

    EditorModalSystem::RenderModals();

    UICaptureSystem::TickDriver(false);

    ProcessDeletionQueues();
}

void EditorLayer::HandleViewportInput()
{
    if (!m_ActiveScene)
        return;

    UpdateGizmoHover();

    if (!TimeGUI::IsAnyModalOrPopupOpen() && !TimeGUI::WantCaptureKeyboard() && m_ViewportFocused &&
        Input::IsKeyPressed(Key::Escape))
    {
        ClearSelection();
    }
}

void EditorLayer::UpdateCamera(float dt)
{
    if (m_ViewportHovered && !TimeGUI::IsAnyModalOrPopupOpen())
    {
        float vpHeight = m_Framebuffer ? (float)m_Framebuffer->GetSpecification().Height : 720.0f;

        // Middle mouse or Right mouse click-drag to pan
        if (TimeGUI::IsMouseDown(2) || TimeGUI::IsMouseDown(1))
        {
            const TEVector2 delta = TimeGUI::GetMouseDelta();
            float factor = (m_CameraZoom * 2.0f) / (vpHeight > 0.0f ? vpHeight : 720.0f);
            m_CameraPosition.x -= delta.x * factor;
            m_CameraPosition.y += delta.y * factor;
        }

        // WASD fly-through navigation when holding Right Click
        if (TimeGUI::IsMouseDown(1))
        {
            float speed = 100.0f * dt;

            if (Input::IsKeyPressed(Key::W))
                m_CameraPosition.y += speed;
            if (Input::IsKeyPressed(Key::S))
                m_CameraPosition.y -= speed;
            if (Input::IsKeyPressed(Key::A))
                m_CameraPosition.x -= speed;
            if (Input::IsKeyPressed(Key::D))
                m_CameraPosition.x += speed;
        }
    }
}

bool EditorLayer::OnMouseScrolled(MouseScrolledEvent &e)
{
    if (m_ViewportHovered && !TimeGUI::IsAnyModalOrPopupOpen() && InputRouting::CanEditorViewportReceiveInput())
    {
        m_CameraZoom -= e.GetYOffset() * (m_CameraZoom * 0.1f);
        if (m_CameraZoom < 0.05f)
            m_CameraZoom = 0.05f;
        return true;
    }
    return false;
}

bool EditorLayer::OnKeyPressed(KeyPressedEvent &e)
{
    if (TimeGUI::WantCaptureKeyboard())
        return false;

    if (e.IsRepeat())
        return false;

    // Dispatch key event to pure-ECS EditorShortcutSystem first, then universal ShortcutManager
    KeyModifier mods = ShortcutManager::QueryCurrentModifiers();
    if (EditorShortcutSystem::DispatchKey(e.GetKeyCode(), mods, m_ViewportFocused ? "Viewport" : "Editor"))
    {
        return true;
    }
    if (ShortcutManager::ProcessKeyPressed(e.GetKeyCode(), mods, "Editor"))
    {
        return true;
    }

    return false;
}

bool EditorLayer::OnMouseButtonPressed(MouseButtonPressedEvent &e) { return false; }

bool EditorLayer::IsEntitySelected(Entity entity) const
{
    return m_SelectedEntities.find(entity) != m_SelectedEntities.end();
}

void EditorLayer::SelectEntity(Entity entity, bool multiSelect, bool toggle)
{
    if (EditorModeComponent *activeMode = EditorWorld::GetActiveMode())
    {
        if (!activeMode->CanSelectEntity(entity))
            return;
    }

    if (!toggle && !multiSelect)
        m_SelectedEntities.clear();

    if (toggle)
    {
        if (m_SelectedEntities.count(entity))
            m_SelectedEntities.erase(entity);
        else
            m_SelectedEntities.insert(entity);
    }
    else
    {
        m_SelectedEntities.insert(entity);
    }
}

void EditorLayer::ClearSelection() { m_SelectedEntities.clear(); }

void EditorLayer::DeleteSelectedEntities()
{
    for (auto entity : m_SelectedEntities)
    {
        m_EntitiesToDelete.push_back(entity);
    }
}

void EditorLayer::CopySelectedEntities()
{
    // Copy active selection references for pasting
    // For immediate scene duplications, DuplicateSelectedEntities() combines Copy + Paste
}

void EditorLayer::PasteSelectedEntities()
{
    if (!m_ActiveScene || m_SelectedEntities.empty())
        return;

    auto &em = m_ActiveScene->GetEntityManager();
    TEArray<EditorUndoEntry> entries;
    TEArray<TERef<EditorEntityUndoState>> createdStates;

    for (auto srcEntity : m_SelectedEntities)
    {
        if (!em.IsValid(srcEntity.GetID()))
            continue;

        TEString baseName = "Entity";
        if (auto *tag = em.GetComponent<TagComponent>(srcEntity))
            baseName = tag->Tag;
        const TEString copyName = baseName + "_Copy";

        TEString serialized;
        SceneSerializer::SerializeEntityToString(m_ActiveScene.get(), srcEntity, serialized);

        auto state = CreateRef<EditorEntityUndoState>();
        state->Name = copyName;
        createdStates.Add(state);

        EditorUndoEntry entry;
        entry.Label = "Duplicate Entity: " + copyName;
        TERef<Scene> scene = m_ActiveScene;
        entry.DoFn = [scene, state, serialized, copyName]()
        {
            if (!scene)
                return;
            if (!state->Snapshot.IsEmpty())
            {
                Entity restored =
                    SceneSerializer::DeserializeEntityFromString(scene.get(), state->Snapshot, state->EntityId);
                if (restored.IsValid())
                {
                    state->EntityId = restored.GetID();
                    scene->MarkDirty(true);
                    return;
                }
            }

            Entity dup = SceneSerializer::DeserializeEntityFromString(scene.get(), serialized, NullEntity);
            if (!dup.IsValid())
                dup = scene->CreateEntity(copyName);
            state->EntityId = dup.GetID();
            if (auto *tag = dup.GetComponent<TagComponent>())
                tag->Tag = copyName;
            if (auto *tc = dup.GetComponent<TransformComponent>())
            {
                tc->Transform.Position.x += 10.0f;
                tc->Transform.Position.y += 10.0f;
            }
            if (auto *tm = dup.GetComponent<TilemapComponent>())
            {
                tm->MarkCollidersDirty();
                if (tm->AutoColliders)
                    tm->RebuildColliders(&scene->GetEntityManager(), dup.GetID());
            }
            SceneSerializer::SerializeEntityToString(scene.get(), dup, state->Snapshot);
            scene->MarkDirty(true);
        };
        entry.UndoFn = [scene, state]()
        {
            if (!scene || state->EntityId == NullEntity)
                return;
            Entity e(state->EntityId, &scene->GetEntityManager());
            if (e.IsValid())
            {
                SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
                scene->DestroyEntity(e);
                scene->MarkDirty(true);
            }
        };
        entries.Add(TEMove(entry));
    }

    if (entries.IsEmpty())
        return;

    if (entries.Num() == 1)
        EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entries[0]));
    else
        EditorWorld::GetUndoHistory().PushAndExecute(EditorUndoActions::MakeBatch(
            "Duplicate " + TEString::FromUInt64(entries.Num()) + " Entities", TEMove(entries)));

    ClearSelection();
    for (size_t i = 0; i < createdStates.Num(); ++i)
    {
        if (createdStates[i]->EntityId != NullEntity && em.IsValid(createdStates[i]->EntityId))
            SelectEntity(Entity(createdStates[i]->EntityId, &em), true);
    }
}

void EditorLayer::DuplicateSelectedEntities()
{
    CopySelectedEntities();
    PasteSelectedEntities();
}

bool EditorLayer::OnShortcut(const TEString &shortcutId)
{
    // 0a. Focused UICodeEdit gets first priority for text editing shortcuts (Undo/Redo/Cut/Copy/Paste/SelectAll)
    if (UICodeEdit::DispatchFocusedShortcut(shortcutId))
        return true;

    // 0b. Global Undo/Redo works even when Action History panel is closed (Edit mode only)
    if (shortcutId == "Editor_Undo" || shortcutId == "Undo" || shortcutId == "Edit_Undo")
    {
        if (m_SceneState != SceneState::Edit)
            return false;
        const bool ok = EditorWorld::GetUndoHistory().Undo();
        if (ok)
            PruneInvalidSelection();
        return ok;
    }
    if (shortcutId == "Editor_Redo" || shortcutId == "Redo" || shortcutId == "Edit_Redo")
    {
        if (m_SceneState != SceneState::Edit)
            return false;
        const bool ok = EditorWorld::GetUndoHistory().Redo();
        if (ok)
            PruneInvalidSelection();
        return ok;
    }

    // 1. Forward to the active Editor Mode
    if (EditorModeComponent *activeMode = EditorWorld::GetActiveMode();
        activeMode && activeMode->OnShortcutFn && activeMode->OnShortcutFn(shortcutId))
    {
        return true;
    }

    // 2. Forward to decentralized pure-ECS EditorWorld session contributors
    if (EditorWorld::DispatchSessionShortcut(shortcutId, GetShared()))
        return true;

    // 3. Forward to open pure-ECS EditorWorld panels
    if (EditorWorld::DispatchPanelShortcut(shortcutId, GetShared()))
        return true;

    return false;
}

void EditorLayer::UpdateGizmoHover() { m_HoveredGizmoAxis = -1; }

void EditorLayer::ProcessDeletionQueues()
{
    if (!m_ActiveScene || (m_EntitiesToDelete.IsEmpty() && m_ComponentsToDelete.IsEmpty()))
        return;

    auto &entityManager = m_ActiveScene->GetEntityManager();

    for (auto &pair : m_ComponentsToDelete)
    {
        const EntityID entId = pair.Key;
        const ComponentID cid = pair.Value;
        if (!entityManager.IsValid(entId))
            continue;

        if (m_SceneState == SceneState::Edit)
        {
            const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadataByID(cid);
            const TEString compName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(cid));
            TEString beforeSnap;
            TEString afterSnap;
            SceneSerializer::SerializeEntityToString(m_ActiveScene.get(), Entity(entId, &entityManager), beforeSnap);
            entityManager.RemoveComponentByID(entId, cid);
            SceneSerializer::SerializeEntityToString(m_ActiveScene.get(), Entity(entId, &entityManager), afterSnap);
            m_ActiveScene->MarkDirty(true);
            EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                "Remove Component: " + compName, m_ActiveScene, entId, beforeSnap, afterSnap));
        }
        else
        {
            entityManager.RemoveComponentByID(entId, cid);
            m_ActiveScene->MarkDirty(true);
        }
    }
    m_ComponentsToDelete.Clear();

    if (!m_EntitiesToDelete.IsEmpty())
    {
        if (m_SceneState == SceneState::Edit)
        {
            TEArray<EditorUndoEntry> delEntries;
            for (auto &entity : m_EntitiesToDelete)
            {
                if (!entityManager.IsValid(entity.GetID()))
                    continue;
                delEntries.Add(EditorUndoActions::MakeDestroyEntity(m_ActiveScene, entity));
            }
            if (delEntries.Num() == 1)
                EditorWorld::GetUndoHistory().PushAndExecute(TEMove(delEntries[0]));
            else if (delEntries.Num() > 1)
                EditorWorld::GetUndoHistory().PushAndExecute(EditorUndoActions::MakeBatch(
                    "Delete " + TEString::FromUInt64(delEntries.Num()) + " Entities", TEMove(delEntries)));
        }
        else
        {
            for (auto &entity : m_EntitiesToDelete)
                m_ActiveScene->DestroyEntity(entity);
            m_ActiveScene->MarkDirty(true);
        }
        m_EntitiesToDelete.Clear();
        PruneInvalidSelection();
    }
}

ViewportClientDesc *EditorLayer::GetActiveViewportClient() const { return EditorWorld::GetActiveViewportClient(); }

void EditorLayer::SetActiveViewportClient(const TEString &clientId) { EditorWorld::SetActiveViewportClient(clientId); }

void EditorLayer::OnScenePlay()
{
    if (m_SceneState == SceneState::Play)
        return;

    m_SceneState = SceneState::Play;
    if (m_ActiveScene)
    {
        m_EditorScene = m_ActiveScene;
        m_RuntimeScene = Scene::Copy(m_EditorScene);
        m_ActiveScene = m_RuntimeScene;
        SceneManager::Get().SetActiveScene(m_ActiveScene);
        m_ActiveScene->OnRuntimeStart();
    }
    EditorWorld::SetActiveViewportClient("GameViewport");
}

void EditorLayer::OnSceneSimulate()
{
    if (m_SceneState == SceneState::Simulate)
        return;

    m_SceneState = SceneState::Simulate;
    if (m_ActiveScene)
    {
        m_EditorScene = m_ActiveScene;
        m_RuntimeScene = Scene::Copy(m_EditorScene);
        m_ActiveScene = m_RuntimeScene;
        SceneManager::Get().SetActiveScene(m_ActiveScene);
        m_ActiveScene->OnRuntimeStart();
    }
    EditorWorld::SetActiveViewportClient("EditorViewport");
}

void EditorLayer::OnScenePause()
{
    if (m_SceneState == SceneState::Edit)
        return;

    if (m_SceneState == SceneState::Play || m_SceneState == SceneState::Simulate)
    {
        m_SceneState = SceneState::Pause;
    }
    else if (m_SceneState == SceneState::Pause)
    {
        m_SceneState = SceneState::Play;
    }
}

void EditorLayer::OnSceneStop()
{
    if (m_SceneState == SceneState::Edit)
        return;

    // Defer teardown to the start of OnUpdate() so mid-frame UI panels & RenderThread
    // never read from a destroyed m_RuntimeScene.
    m_PendingSceneStop = true;
}

void EditorLayer::ExecuteSceneStop()
{
    if (m_SceneState == SceneState::Edit)
        return;

    m_SceneState = SceneState::Edit;
    m_SelectedEntities.Clear();
    EditorWorld::SetActiveViewportClient("EditorViewport");
    if (m_ActiveScene && m_RuntimeScene)
    {
        m_ActiveScene->OnRuntimeStop();
        EditorWorld::UnregisterSavable("ActiveScene");
        m_ActiveScene = m_EditorScene;
        SceneManager::Get().SetActiveScene(m_ActiveScene);
        // Keep the stopped runtime scene alive for 2 frames so the Dedicated Render Thread
        // finishes rendering any in-flight RenderWorld read frame that references its components.
        m_RetiredRuntimeScene = m_RuntimeScene;
        m_RetiredSceneFrames = 2;
        m_RuntimeScene.reset();
        if (m_EditorScene)
        {
            m_EditorScene->RegisterAsSavable();
        }
    }
}

void EditorLayer::PopulateOverlaysAndPanels()
{
    // Initialize decentralized pure-ECS panels & auto-register Window menu commands
    EditorWorld::AttachPanels();

    // Populate decentralized pure-ECS menubar/toolbar/viewport-overlay contributors
    EditorWorld::PopulateSessionContributors(GetShared());
}
