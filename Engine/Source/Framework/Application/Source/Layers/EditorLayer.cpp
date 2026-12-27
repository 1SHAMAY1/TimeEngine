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
#include "PlayerCameraComponent.hpp"
#include "AmbientLightComponent.hpp"
#include "Settings/EngineSettings.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/Modes/SelectionMode.hpp"
#include "Editor/Modes/TilemapPainterMode.hpp"
#include "EditorGizmoOverlays.hpp"
#include "EditorLayoutManager.hpp"
#include "EditorMenubarOverlay.hpp"
#include "EditorMenubarRegistry.hpp"
#include "EditorMode.hpp"
#include "EditorPanel.hpp"
#include "EditorSaveManager.hpp"
#include "EditorToolbar.hpp"
#include "EditorToolbarOverlay.hpp"
#include "EditorToolbarRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "ViewportOverlayRegistry.hpp"
#include "Input.hpp"
#include "InputRouter.hpp"
#include "ClientUINavigationProcessor.hpp"
#include "Editor/Viewport/EditorViewportClient.hpp"
#include "Editor/Viewport/GameViewportClient.hpp"
#include "ShortcutManager.hpp"
#include "Framebuffer.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "TEColor.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "Time/Instrumentor.hpp"
#include "CollisionTypes.hpp"
#include "Editor/History/EditorCommandHistory.hpp"
#include "VCSManager.hpp"

#ifndef TE_BIND_EVENT_FN
#define TE_BIND_EVENT_FN(fn)                                                                                           \
    [this](auto &&...args) -> decltype(auto) { return this->fn(TEForward<decltype(args)>(args)...); }
#endif

const TEArray<TEScope<EditorMode>> &EditorLayer::GetGlobalModes() { return EditorModeRegistry::GetModes(); }

void EditorLayer::SetGlobalActiveMode(const TEString &name) { EditorModeRegistry::SetActiveMode(name); }

EditorMode *EditorLayer::GetGlobalActiveMode() { return EditorModeRegistry::GetActiveMode(); }

EditorLayer::EditorLayer(const TEString &startScene, const TEString &name) : Layer(name), m_StartScenePath(startScene)
{
}

EditorLayer::~EditorLayer() {}

void EditorLayer::SetActiveScene(TERef<Scene> scene)
{
    ClearSelection();
    m_HoveredEntity = Entity();
    m_ActiveScene = scene;
    SceneManager::Get().SetActiveScene(scene);
}

void EditorLayer::OnAttach()
{
    TE_CORE_INFO("EditorLayer::OnAttach processing...");

    // Apply clean modern editor theme
    EditorUtils::SetEditorThemeColors();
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

    // Initialize Version Control Subsystem
    VCSManager::Get().Init(projectDir);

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
            EditorSaveManager::RegisterSavable(m_ActiveScene);
            TE_CORE_INFO("Loaded Startup Scene: %s", startScenePath.c_str());
        }
    }
    SceneManager::Get().SetActiveScene(m_ActiveScene);

    EditorModeRegistry::RegisterMode<SelectionMode>();
    EditorModeRegistry::RegisterMode<TilemapPainterMode>();
    EditorModeRegistry::SetActiveMode("Selection Mode");

    // Connect universal shortcut listener
    ShortcutManager::AddListener("EditorLayer", [this](const TEString &shortcutId) { return OnShortcut(shortcutId); });

    // Initialize decentralized InputRouter processors and polymorphic ViewportClients
    InputRouter::Get().RegisterProcessor(CreateRef<ClientUINavigationProcessor>());
    m_EditorViewportClient = CreateRef<EditorViewportClient>();
    m_GameViewportClient = CreateRef<GameViewportClient>(false);
    SetActiveViewportClient(m_EditorViewportClient);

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
    TE_CORE_INFO("EditorLayer::OnDetach processing...");
    ShortcutManager::RemoveListener("EditorLayer");
    if (m_ActiveViewportClient)
    {
        m_ActiveViewportClient->OnDeactivate();
        m_ActiveViewportClient.reset();
    }
    InputRouter::Get().UnregisterProcessor("ClientUINavigationProcessor");
    InputRouter::Get().ReleaseSurfaceCapture();

    // Cleanly release all savables and asset editor tabs before static deinitialization
    AssetEditorRegistry::Clear();
    EditorSaveManager::Clear();
    UIIconAtlas::Get().Shutdown();

    // Cleanly release all active panel and overlay instances
    m_Panels.Clear();
    m_ToolbarOverlayOwners.Clear();
    m_ViewportOverlayOwners.Clear();
    m_ToolbarItems.Clear();
    m_ViewportItems.Clear();
    m_MenubarItems.Clear();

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

    InputRouter &router = InputRouter::Get();
    router.BeginFrame();
    router.Tick(dt);

    if (router.CanEditorViewportReceiveInput())
    {
        UpdateCamera(dt);
        HandleViewportInput();
    }

    if (m_ActiveViewportClient)
    {
        m_ActiveViewportClient->OnUpdate(dt, router.GetActiveSurface());
    }

    // Tick universal auto-save
    EditorSaveManager::OnUpdate(dt);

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
    if (EditorMode *activeMode = EditorModeRegistry::GetActiveMode())
        activeMode->OnUpdate(dt);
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
        m_Framebuffer = Framebuffer::Create(fbSpec);
        m_LightMapFramebuffer = Framebuffer::Create(fbSpec);
    }
    else if (m_PendingViewportSize.x > 0.0f && m_PendingViewportSize.y > 0.0f)
    {
        uint32_t targetW = (uint32_t)m_PendingViewportSize.x;
        uint32_t targetH = (uint32_t)m_PendingViewportSize.y;
        const FramebufferSpecification &spec = m_Framebuffer->GetSpecification();
        if (spec.Width != targetW || spec.Height != targetH)
        {
            // Keep the previous framebuffer alive until next frame so ImGui drawData recorded
            // on the Widget thread this frame does not bind a freed SRV/texture in RenderDrawData.
            m_RetiredFramebuffer = m_Framebuffer;
            FramebufferSpecification newSpec = spec;
            newSpec.Width = targetW;
            newSpec.Height = targetH;
            m_Framebuffer = Framebuffer::Create(newSpec);
            if (m_LightMapFramebuffer)
                m_LightMapFramebuffer->Resize(targetW, targetH);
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
        RenderCommand::SetClearColor({0.1f, 0.1f, 0.1f, 1.0f});
        RenderCommand::Clear();

        if (m_Renderer2D)
        {
            if (!m_HasExtractedFrame)
            {
                OnExtractRenderWorld();
            }

            m_Renderer2D->BeginFrame(reinterpret_cast<const TEMatrix4 &>(m_ExtractedViewProj));

            // Scene Rendering via pre-extracted double-buffered RenderWorld (immutable on RenderThread)
            if (m_HasExtractedFrame)
            {
                m_Renderer2D->SubmitRenderWorld(m_RenderWorld.GetReadFrame());
            }

            m_Renderer2D->EndFrame();
            m_Renderer2D->Flush();
        }

        m_Framebuffer->Unbind();
    }

    // Render offscreen viewports for any open Asset Editors on the Dedicated Render Thread
    AssetEditorRegistry::OnRender();
}

bool EditorLayer::OnWindowClose(WindowCloseEvent &e)
{
    if (EditorSaveManager::HasUnsavedChanges())
    {
        EditorSaveManager::RequestSavePrompt(true);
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

    // Route through decentralized priority-ordered InputRouter
    InputRouter &router = InputRouter::Get();
    if (router.DispatchEvent(event))
        return;

    // Escape fallback releases PIE viewport capture if Client UI didn't consume it
    if (router.GetActiveSurface().IsGameplayActive && router.IsSurfaceCaptured())
    {
        dispatcher.Dispatch<KeyPressedEvent>(
            [&](KeyPressedEvent &e)
            {
                if (!e.IsRepeat() && e.GetKeyCode() == Key::Escape)
                {
                    router.ReleaseSurfaceCapture();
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
    static bool opt_fullscreen_persistant = true;
    bool opt_fullscreen = opt_fullscreen_persistant;
    static TimeGUI::TimeGUIDockNodeFlags dockspace_flags = TimeGUI::TimeGUIDockNodeFlags_NoWindowMenuButton;

    TimeGUI::TimeGUIWindowFlags window_flags =
        TimeGUI::TimeGUIWindowFlags_MenuBar | TimeGUI::TimeGUIWindowFlags_NoDocking;
    if (opt_fullscreen)
    {
        TimeGUI::TimeGUIViewport mainViewport = TimeGUI::GetMainViewport();
        TimeGUI::SetNextWindowPos(mainViewport.Pos);
        TimeGUI::SetNextWindowSize(mainViewport.Size);
        TimeGUI::SetNextWindowViewport(mainViewport.ID);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowRounding, 0.0f);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowBorderSize, 0.0f);
        window_flags |= TimeGUI::TimeGUIWindowFlags_NoTitleBar | TimeGUI::TimeGUIWindowFlags_NoCollapse |
                        TimeGUI::TimeGUIWindowFlags_NoResize | TimeGUI::TimeGUIWindowFlags_NoMove;
        window_flags |= TimeGUI::TimeGUIWindowFlags_NoBringToFrontOnFocus | TimeGUI::TimeGUIWindowFlags_NoNavFocus;
    }

    if (dockspace_flags & TimeGUI::TimeGUIDockNodeFlags_PassthruCentralNode)
        window_flags |= TimeGUI::TimeGUIWindowFlags_NoBackground;

    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0.0f, 0.0f));
    TimeGUI::Begin("DockSpace Demo", &dockspaceOpen, window_flags);
    TimeGUI::PopStyleVar();

    if (opt_fullscreen)
        TimeGUI::PopStyleVar(2);

    EditorMenubarRegistry::OnTimeGUIRender();

    EditorToolbar::OnTimeGUIRender(nullptr, nullptr, nullptr);

    auto &io = TimeGUI::GetIO();
    if (io.ConfigFlags & TimeGUI::TimeGUIConfigFlags_DockingEnable)
    {
        unsigned int dockspace_id = TimeGUI::GetID("MyDockSpace");
        TimeGUI::DockSpace(dockspace_id, TEVector2(0.0f, 0.0f), dockspace_flags);

        if (EditorLayoutManager::Get().NeedsDefaultRebuild())
        {
            EditorLayoutManager::Get().BuildDefaultTopology(dockspace_id);
            TimeGUI::End();
            return;
        }
    }

    // Render active mode polymorphically
    EditorMode *activeMode = EditorModeRegistry::GetActiveMode();
    if (activeMode)
    {
        activeMode->OnTimeGUIRender();
    }

    // Render registered panels
    for (auto &panel : m_Panels)
    {
        if (panel && panel->IsVisible())
        {
            if (!activeMode || activeMode->IsPanelAllowed(panel->GetID()))
            {
                static TEArray<TEString> s_PanelScopeNames;
                const TEString panelId = panel->GetID();
                const char *panelScopeName = nullptr;
                for (size_t i = 0; i < s_PanelScopeNames.Num(); ++i)
                {
                    if (s_PanelScopeNames[i] == panelId)
                    {
                        panelScopeName = s_PanelScopeNames[i].c_str();
                        break;
                    }
                }
                if (!panelScopeName)
                {
                    s_PanelScopeNames.Add(panelId);
                    panelScopeName = s_PanelScopeNames[s_PanelScopeNames.Num() - 1].c_str();
                }
                TE_PROFILE_CATEGORY("UI", panelScopeName);
                panel->OnTimeGUIRender(GetShared());
            }
        }
    }

    // Render open Asset Editor layers/tabs
    {
        TE_PROFILE_CATEGORY("UI", "AssetEditorRegistry");
        AssetEditorRegistry::OnTimeGUIRender();
    }

    ProcessDeletionQueues();

    TimeGUI::End();
}

void EditorLayer::HandleViewportInput()
{
    if (!m_ActiveScene)
        return;

    UpdateGizmoHover();

    if (m_ViewportFocused && TimeGUI::IsKeyPressed(TimeGUI::TimeGUIKey_Escape))
    {
        ClearSelection();
    }
}

void EditorLayer::UpdateCamera(float dt)
{
    if (m_ViewportHovered)
    {
        float vpHeight = m_Framebuffer ? (float)m_Framebuffer->GetSpecification().Height : 720.0f;

        // Middle mouse or Right mouse click-drag to pan
        if (TimeGUI::IsMouseDragging(TimeGUI::TimeGUIMouseButton_Middle) ||
            TimeGUI::IsMouseDragging(TimeGUI::TimeGUIMouseButton_Right))
        {
            TEVector2 delta = TimeGUI::GetMouseDragDelta(TimeGUI::IsMouseDragging(TimeGUI::TimeGUIMouseButton_Middle)
                                                             ? TimeGUI::TimeGUIMouseButton_Middle
                                                             : TimeGUI::TimeGUIMouseButton_Right);
            float factor = (m_CameraZoom * 2.0f) / (vpHeight > 0.0f ? vpHeight : 720.0f);
            m_CameraPosition.x -= delta.x * factor;
            m_CameraPosition.y += delta.y * factor;
            TimeGUI::ResetMouseDragDelta(TimeGUI::IsMouseDragging(TimeGUI::TimeGUIMouseButton_Middle)
                                             ? TimeGUI::TimeGUIMouseButton_Middle
                                             : TimeGUI::TimeGUIMouseButton_Right);
        }

        // WASD fly-through navigation when holding Right Click
        if (TimeGUI::IsMouseDown(TimeGUI::TimeGUIMouseButton_Right))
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
    if (m_ViewportHovered && InputRouter::Get().CanEditorViewportReceiveInput())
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
    if (TimeGUI::GetIO().WantTextInput)
        return false;

    if (e.IsRepeat())
        return false;

    // Dispatch key event to universal ShortcutManager
    KeyModifier mods = ShortcutManager::QueryCurrentModifiers();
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
    if (EditorMode *activeMode = EditorModeRegistry::GetActiveMode())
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
    TEArray<Entity> newSelection;

    for (auto srcEntity : m_SelectedEntities)
    {
        TEString name = "Entity_Copy";
        if (auto *tag = em.GetComponent<TagComponent>(srcEntity))
            name = tag->Tag + "_Copy";

        Entity newEntity = m_ActiveScene->CreateEntity(name);

        if (auto *srcTrans = em.GetComponent<TransformComponent>(srcEntity))
        {
            if (auto *dstTrans = em.GetComponent<TransformComponent>(newEntity))
            {
                dstTrans->Transform = srcTrans->Transform;
                dstTrans->Transform.Position.x += 10.0f;
                dstTrans->Transform.Position.y += 10.0f;
            }
        }

        if (auto *srcTilemap = em.GetComponent<TilemapComponent>(srcEntity))
        {
            if (auto *dstTilemap = em.AddComponent<TilemapComponent>(newEntity))
            {
                dstTilemap->TileSize = srcTilemap->TileSize;
                dstTilemap->AutoColliders = srcTilemap->AutoColliders;
                dstTilemap->TileSetHandle = srcTilemap->TileSetHandle;
                dstTilemap->MaterialHandle = srcTilemap->MaterialHandle;
                dstTilemap->GetLayersMutable() = srcTilemap->GetLayers();
                dstTilemap->MarkCollidersDirty();
                if (dstTilemap->AutoColliders)
                {
                    dstTilemap->RebuildColliders(&em, newEntity.GetID());
                }
            }
        }
        newSelection.push_back(newEntity);
    }

    ClearSelection();
    for (auto e : newSelection)
        SelectEntity(e, true);

    if (m_ActiveScene)
        m_ActiveScene->MarkDirty(true);
}

void EditorLayer::DuplicateSelectedEntities()
{
    CopySelectedEntities();
    PasteSelectedEntities();
}

bool EditorLayer::OnShortcut(const TEString &shortcutId)
{
    // 1. Forward to the active Editor Mode
    if (EditorMode *activeMode = EditorModeRegistry::GetActiveMode())
    {
        if (activeMode->OnShortcut(shortcutId))
            return true;
    }

    // 2. Forward to registered Toolbar Overlays
    for (auto &toolbarOverlay : m_ToolbarOverlayOwners)
    {
        if (toolbarOverlay && toolbarOverlay->OnShortcut(shortcutId, GetShared()))
            return true;
    }

    // 3. Forward to registered Viewport Overlays
    for (auto &viewportOverlay : m_ViewportOverlayOwners)
    {
        if (viewportOverlay && viewportOverlay->OnShortcut(shortcutId, GetShared()))
            return true;
    }

    // 4. Forward to registered visible Editor Panels
    for (auto &panel : m_Panels)
    {
        if (panel && panel->IsVisible())
        {
            if (panel->OnShortcut(shortcutId, GetShared()))
                return true;
        }
    }

    return false;
}

void EditorLayer::UpdateGizmoHover() { m_HoveredGizmoAxis = -1; }

void EditorLayer::ProcessDeletionQueues()
{
    if (m_EntitiesToDelete.IsEmpty() && m_ComponentsToDelete.IsEmpty())
        return;

    auto &entityManager = m_ActiveScene->GetEntityManager();

    for (auto &pair : m_ComponentsToDelete)
    {
        entityManager.RemoveComponentByID(pair.Key, pair.Value);
    }
    m_ComponentsToDelete.Clear();

    for (auto &entity : m_EntitiesToDelete)
    {
        m_ActiveScene->DestroyEntity(entity);
        if (m_SelectedEntities.Contains(entity))
            m_SelectedEntities.Remove(entity);
    }
    m_EntitiesToDelete.Clear();

    if (m_ActiveScene)
        m_ActiveScene->MarkDirty(true);
}

void EditorLayer::SetActiveViewportClient(TERef<IViewportClient> client)
{
    if (m_ActiveViewportClient == client)
        return;

    if (m_ActiveViewportClient)
        m_ActiveViewportClient->OnDeactivate();

    m_ActiveViewportClient = client;

    if (m_ActiveViewportClient)
        m_ActiveViewportClient->OnActivate();
}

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
    SetActiveViewportClient(m_GameViewportClient);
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
    SetActiveViewportClient(m_EditorViewportClient);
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
    SetActiveViewportClient(m_EditorViewportClient);
    if (m_ActiveScene && m_RuntimeScene)
    {
        m_ActiveScene->OnRuntimeStop();
        EditorSaveManager::UnregisterSavable(m_RuntimeScene);
        m_ActiveScene = m_EditorScene;
        SceneManager::Get().SetActiveScene(m_ActiveScene);
        // Keep the stopped runtime scene alive for 2 frames so the Dedicated Render Thread
        // finishes rendering any in-flight RenderWorld read frame that references its components.
        m_RetiredRuntimeScene = m_RuntimeScene;
        m_RetiredSceneFrames = 2;
        m_RuntimeScene.reset();
        if (m_EditorScene)
        {
            EditorSaveManager::RegisterSavable(m_EditorScene);
        }
    }
}

void EditorLayer::RegisterToolbarItem(const EditorToolbarItem &item)
{
    m_ToolbarItems.Add(item);
    EditorToolbarRegistry::RegisterItem(item);
}

void EditorLayer::RegisterToolbarOverlay(TERef<IEditorToolbarOverlay> overlay)
{
    if (overlay)
    {
        m_ToolbarOverlayOwners.Add(overlay);
        overlay->RegisterToolbarItems(GetShared());
    }
}

void EditorLayer::RegisterViewportOverlayItem(const ViewportOverlayItem &item)
{
    m_ViewportItems.Add(item);
    ViewportOverlayRegistry::RegisterItem(item);
}

void EditorLayer::RegisterViewportOverlay(TERef<IViewportOverlay> overlay)
{
    if (overlay)
    {
        m_ViewportOverlayOwners.Add(overlay);
    }
}

void EditorLayer::RegisterMenubarItem(const EditorMenubarItem &item)
{
    m_MenubarItems.Add(item);
    EditorMenubarRegistry::RegisterItem(item);
}

void EditorLayer::RegisterEditorPanel(TERef<IEditorPanel> panel)
{
    if (panel)
    {
        m_Panels.Add(panel);
    }
}

void EditorLayer::PopulateOverlaysAndPanels()
{
    // Query decentralized toolbar overlays from registry
    for (auto &overlay : EditorToolbarOverlayRegistry::GetOverlays())
    {
        RegisterToolbarOverlay(overlay);
    }

    // Query decentralized viewport overlays (including gizmos) from registry
    for (auto &overlay : ViewportOverlayOwnerRegistry::GetOverlays())
    {
        if (auto gizmo = DynamicCastRef<GizmoOverlay>(overlay))
        {
            gizmo->RegisterViewportItem(GetShared());
        }
        RegisterViewportOverlay(overlay);
    }

    // Query decentralized panels from registry
    for (auto &panel : EditorPanelRegistry::GetPanels())
    {
        RegisterEditorPanel(panel);
    }

    // Register Window Menubar Items for all Panels automatically
    for (auto &panel : m_Panels)
    {
        if (!panel || !panel->IsWindowMenuExposed())
            continue;

        TEString panelId = panel->GetID();
        EditorMenubarItem item;
        item.id = "Window." + panelId;
        item.category = "Window";
        item.label = panel->GetTitle();
        item.priority = 100;
        item.isVisible = [panelId]() -> bool
        {
            EditorMode *mode = EditorModeRegistry::GetActiveMode();
            return !mode || mode->IsPanelAllowed(panelId);
        };
        item.isChecked = [panel]() { return panel->IsVisible(); };
        item.onClick = [panel]() { panel->SetVisible(!panel->IsVisible()); };
        RegisterMenubarItem(item);
    }

    // Query decentralized menubar overlays (File, Edit, Window, etc.)
    for (auto &overlay : EditorMenubarOverlayRegistry::GetOverlays())
    {
        if (overlay)
        {
            overlay->RegisterMenubarItems(GetShared());
        }
    }
}

TEArray<EditorToolbarItem> EditorLayer::GetToolbarItemsByAlignment(EditorToolbarAlignment align) const
{
    return EditorToolbarRegistry::GetItems(align);
}

TEArray<ViewportOverlayItem> EditorLayer::GetViewportItemsByCornerAndAlignment(ViewportOverlayCorner corner,
                                                                               ViewportOverlayAlignment align) const
{
    return ViewportOverlayRegistry::GetItems(corner, align);
}

TEArray<TERef<IEditorPanel>> EditorLayer::GetRegisteredPanels() const { return m_Panels; }

TERef<IEditorPanel> EditorLayer::GetPanelByID(const TEString &id) const
{
    for (const auto &panel : m_Panels)
    {
        if (panel && panel->GetID() == id)
            return panel;
    }
    return nullptr;
}
