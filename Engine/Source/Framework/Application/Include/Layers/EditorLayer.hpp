#pragma once

#include "Events/ApplicationEvent.h"
#include "Events/KeyEvent.h"
#include "Events/MouseEvent.h"
#include "Scene.hpp"
#include "EditorMenubarRegistry.hpp"
#include "EditorToolbarRegistry.hpp"
#include "ViewportOverlayRegistry.hpp"
#include "GameplayUtils.hpp"
#include "Layers/Layer.hpp"
#include "ECS/RenderWorld.hpp"
#include "Editor/Viewport/IViewportClient.hpp"

class TE_API EditorLayer : public Layer
{
public:
    EditorLayer(const TEString &startScene = "", const TEString &name = "EditorLayer");
    virtual ~EditorLayer();

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(Timestep ts) override;
    virtual void OnExtractRenderWorld() override;
    virtual void OnRender() override;
    virtual void OnTimeGUIRender() override;
    virtual void OnEvent(Event &event) override;

    TERef<EditorLayer> GetShared() { return StaticCastRef<EditorLayer>(shared_from_this()); }

    enum class SceneState
    {
        Edit = 0,
        Play = 1,
        Pause = 2,
        Simulate = 3
    };
    enum class GizmoType
    {
        None = -1,
        Translate = 0,
        Rotate = 1,
        Scale = 2
    };

    // Scene lifecycle
    void OnScenePlay();
    void OnSceneSimulate();
    void OnScenePause();
    void OnSceneStop();
    SceneState GetSceneState() const { return m_SceneState; }

    TERef<Scene> GetActiveScene() const { return m_ActiveScene; }
    void SetActiveScene(TERef<Scene> scene);
    TERef<class Framebuffer> GetFramebuffer() const { return m_Framebuffer; }
    TERef<class Framebuffer> GetLightMapFramebuffer() const { return m_LightMapFramebuffer; }
    TERef<IViewportClient> GetActiveViewportClient() const { return m_ActiveViewportClient; }
    void SetActiveViewportClient(TERef<IViewportClient> client);
    TEVector2 GetViewportPos() const { return m_ViewportPos; }
    void SetViewportPos(const TEVector2 &pos) { m_ViewportPos = pos; }
    bool IsViewportFocused() const { return m_ViewportFocused; }
    void SetViewportFocused(bool focused) { m_ViewportFocused = focused; }
    bool IsViewportHovered() const { return m_ViewportHovered; }
    void SetViewportHovered(bool hovered) { m_ViewportHovered = hovered; }
    TEVector2 GetPendingViewportSize() const { return m_PendingViewportSize; }
    void SetPendingViewportSize(const TEVector2 &size) { m_PendingViewportSize = size; }
    void SetViewportSizeChanged(bool changed) { m_ViewportSizeChanged = changed; }
    Entity GetHoveredEntity() const { return m_HoveredEntity; }
    void SetHoveredEntity(Entity entity) { m_HoveredEntity = entity; }

    // Camera getters & setters
    TEVector GetCameraPosition() const { return m_CameraPosition; }
    void SetCameraPosition(const TEVector &pos) { m_CameraPosition = pos; }
    float GetCameraZoom() const { return m_CameraZoom; }
    void SetCameraZoom(float zoom) { m_CameraZoom = zoom; }

    // Editor modes
    static const TEArray<TEScope<class EditorMode>> &GetGlobalModes();
    static void SetGlobalActiveMode(const TEString &name);
    static class EditorMode *GetGlobalActiveMode();

    // Selection & Actions
    void SelectEntity(Entity entity, bool multiSelect = false, bool toggle = false);
    void ClearSelection();
    const TESet<Entity> &GetSelectedEntities() const { return m_SelectedEntities; }
    void TriggerDeleteSelectedEntities() { DeleteSelectedEntities(); }
    void DuplicateSelectedEntities();
    void CopySelectedEntities();
    void PasteSelectedEntities();

    // Universal Shortcut listener
    bool OnShortcut(const TEString &shortcutId);

    // Gizmo
    GizmoType GetGizmoType() const { return m_GizmoType; }
    void SetGizmoType(GizmoType type) { m_GizmoType = type; }
    bool IsGizmoDragging() const { return m_IsGizmoDragging; }
    void SetGizmoDragging(bool dragging) { m_IsGizmoDragging = dragging; }

    // Decentralized registration
    void RegisterToolbarItem(const struct EditorToolbarItem &item);
    void RegisterToolbarOverlay(TERef<class IEditorToolbarOverlay> overlay);
    void RegisterViewportOverlayItem(const struct ViewportOverlayItem &item);
    void RegisterViewportOverlay(TERef<class IViewportOverlay> overlay);
    void RegisterMenubarItem(const struct EditorMenubarItem &item);
    void RegisterEditorPanel(TERef<class IEditorPanel> panel);
    void PopulateOverlaysAndPanels();

    // Queries
    TEArray<EditorToolbarItem> GetToolbarItemsByAlignment(EditorToolbarAlignment align) const;
    TEArray<ViewportOverlayItem> GetViewportItemsByCornerAndAlignment(ViewportOverlayCorner corner,
                                                                      ViewportOverlayAlignment align) const;
    TEArray<TERef<class IEditorPanel>> GetRegisteredPanels() const;
    TERef<class IEditorPanel> GetPanelByID(const TEString &id) const;

    template <typename T> TERef<T> GetPanel() const
    {
        for (auto &panel : m_Panels)
        {
            if (auto casted = DynamicCastRef<T>(panel))
                return casted;
        }
        return nullptr;
    }

    void QueueComponentDeletion(EntityID id, ComponentID compID)
    {
        m_ComponentsToDelete.Add(TEPair<EntityID, ComponentID>(id, compID));
    }

private:
    bool OnWindowClose(class WindowCloseEvent &e);
    bool OnKeyPressed(KeyPressedEvent &e);
    bool OnMouseButtonPressed(MouseButtonPressedEvent &e);
    bool OnMouseScrolled(MouseScrolledEvent &e);

    bool IsEntitySelected(Entity entity) const;
    void DeleteSelectedEntities();
    void UpdateCamera(float dt);
    void HandleViewportInput();
    void UpdateGizmoHover();
    void ProcessDeletionQueues();
    void ExecuteSceneStop();

    // Scene
    SceneState m_SceneState = SceneState::Edit;
    bool m_PendingSceneStop = false;
    TEString m_StartScenePath;
    TERef<Scene> m_ActiveScene;
    TERef<Scene> m_EditorScene;
    TERef<Scene> m_RuntimeScene;
    TERef<Scene> m_RetiredRuntimeScene;
    int32 m_RetiredSceneFrames = 0;
    TESet<Entity> m_SelectedEntities;

    // Gizmo
    GizmoType m_GizmoType = GizmoType::Translate;
    int m_GizmoOperation = -1;
    int m_HoveredGizmoAxis = -1;
    bool m_IsGizmoDragging = false;

    // Viewport
    bool m_ViewportFocused = false;
    bool m_ViewportHovered = false;
    bool m_ViewportSizeChanged = false;
    TEVector2 m_ViewportPos = {0, 0};
    TEVector2 m_PendingViewportSize = {0, 0};
    Entity m_HoveredEntity;

    // Camera
    TEVector m_CameraPosition = {0.0f, 0.0f, 10.0f};
    float m_CameraZoom = 10.0f;

    // Rendering
    TERef<class Framebuffer> m_Framebuffer;
    TERef<class Framebuffer> m_RetiredFramebuffer;
    TERef<class Framebuffer> m_LightMapFramebuffer;
    TERef<class Renderer2D> m_Renderer2D;
    RenderWorld m_RenderWorld;
    TEMatrix4 m_ExtractedViewProj = TEMatrix4(1.0f);
    bool m_HasExtractedFrame = false;

    // Registries (populated by overlays/panels)
    TEArray<struct EditorToolbarItem> m_ToolbarItems;
    TEArray<TERef<class IEditorToolbarOverlay>> m_ToolbarOverlayOwners;
    TEArray<struct ViewportOverlayItem> m_ViewportItems;
    TEArray<TERef<class IViewportOverlay>> m_ViewportOverlayOwners;
    TEArray<struct EditorMenubarItem> m_MenubarItems;
    TEArray<TERef<class IEditorPanel>> m_Panels;

    // Deletion queues
    TEArray<Entity> m_EntitiesToDelete;

    // Polymorphic viewport clients
    TERef<IViewportClient> m_EditorViewportClient;
    TERef<IViewportClient> m_GameViewportClient;
    TERef<IViewportClient> m_ActiveViewportClient;
    TEArray<TEPair<EntityID, ComponentID>> m_ComponentsToDelete;
};
