#pragma once
#include "EntityManager.hpp"
#include "Editor/ECS/EditorWorld.hpp"

class TE_API SceneHierarchyPanel
{
public:
    SceneHierarchyPanel();
    TEString GetID() const { return "SceneHierarchy"; }
    TEString GetTitle() const { return "Scene Hierarchy"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsDefaultOpen() const { return true; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::RightTop; }
    int GetDefaultDockPriority() const { return 10; }
    void OnTimeGUIRender(TERef<EditorLayer> editor);
    void DrawCreateEntityModal();
    bool IsCreateEntityModalOpen() const { return m_ShowCreateEntityModal; }
    void OpenCreateEntityModal()
    {
        m_ShowCreateEntityModal = true;
        m_SelectedPresetName = "Empty Entity";
    }
    void CloseCreateEntityModal() { m_ShowCreateEntityModal = false; }
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor);

private:
    struct HierarchyDrawContext
    {
        EditorModeComponent *ActiveMode = nullptr;
        TimeGUITextureID AtlasTexID = 0;
        TEVector2 AddUVMin = TEVector2(0.0f, 0.0f);
        TEVector2 AddUVMax = TEVector2(0.0f, 0.0f);
        TEVector2 DelUVMin = TEVector2(0.0f, 0.0f);
        TEVector2 DelUVMax = TEVector2(0.0f, 0.0f);
        bool HasAddIcon = false;
        bool HasDelIcon = false;
        bool HasSearchFilter = false;
        bool HasSelection = false;
        bool InputAllowed = false;
        bool LeftClicked = false;
        bool LeftMouseDown = false;
        bool DragPayloadActive = false;
        float ClipMinY = 0.0f;
        float ClipMaxY = 100000.0f;
        TEVector2 MousePos = TEVector2(0.0f, 0.0f);
        mutable TEString LabelScratch;
        TEColor SuccessFill = TEColor(0.14f, 0.34f, 0.20f, 0.85f);
        TEColor SuccessHover = TEColor(0.18f, 0.44f, 0.26f, 0.95f);
        TEColor SuccessBorder = TEColor(0.24f, 0.62f, 0.34f, 0.90f);
        TEColor BtnFill = TEColor(0.14f, 0.16f, 0.20f, 0.85f);
        TEColor BtnHover = TEColor(0.20f, 0.23f, 0.28f, 0.95f);
        TEColor BtnBorder = TEColor(0.26f, 0.29f, 0.35f, 0.85f);
    };

    void DrawEntityNode(EntityID entityID, EntityManager &em, TERef<EditorLayer> editor, Entity &entityToDelete,
                        const HierarchyDrawContext &ctx);

    bool m_Visible = true;
    TERef<class UISearchBar> m_SearchBar;
    TERef<class UISearchBar> m_CreateModalSearchBar;
    bool m_ShowCreateEntityModal = false;
    TEString m_SelectedPresetName;
    TEWeakRef<EditorLayer> m_LastEditor;
    EntityID m_RenamingEntityID = 0;
    bool m_FocusedRenamingInput = false;
    bool m_Focused = false;
    bool m_Hovered = false;
};
