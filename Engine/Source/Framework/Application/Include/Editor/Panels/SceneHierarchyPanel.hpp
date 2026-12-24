#pragma once
#include "EntityManager.hpp"
#include "Editor/Panels/IEditorPanel.hpp"

class TE_API SceneHierarchyPanel : public IEditorPanel
{
public:
    SceneHierarchyPanel();
    TEString GetID() const override { return "SceneHierarchy"; }
    TEString GetTitle() const override { return "Scene Hierarchy"; }
    bool IsDefaultOpen() const override { return true; }
    EDockLocation GetDefaultDockLocation() const override { return EDockLocation::RightTop; }
    int GetDefaultDockPriority() const override { return 10; }
    void OnTimeGUIRender(TERef<EditorLayer> editor) override;
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor) override;

private:
    void DrawEntityNode(EntityID entityID, EntityManager &em, TERef<EditorLayer> editor, Entity &entityToDelete);

    TERef<class UISearchBar> m_SearchBar;
    TERef<class UISearchBar> m_CreateModalSearchBar;
    bool m_ShowCreateEntityModal = false;
    TEString m_SelectedPresetName;
    EntityID m_RenamingEntityID = 0;
    bool m_FocusedRenamingInput = false;
    bool m_Focused = false;
    bool m_Hovered = false;
};
