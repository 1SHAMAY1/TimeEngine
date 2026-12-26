#pragma once
#include "EntityManager.hpp"
#include "Editor/Panels/IEditorPanel.hpp"

class TE_API InspectorPanel : public IEditorPanel
{
public:
    InspectorPanel();
    TEString GetID() const override { return "Inspector"; }
    TEString GetTitle() const override { return "Properties"; }
    bool IsDefaultOpen() const override { return true; }
    EDockLocation GetDefaultDockLocation() const override { return EDockLocation::RightBottom; }
    int GetDefaultDockPriority() const override { return 10; }
    void OnTimeGUIRender(TERef<EditorLayer> editor) override;

private:
    TERef<class UISearchBar> m_SearchBar;
    TEString m_AddComponentFilter;
    ComponentID m_SelectedComponentID = NullComponentID;
    Entity m_SelectedToAddComponent;
    bool m_ShouldOpenAddComponentPopup = false;
    ComponentID m_ComponentParentForAddID = NullComponentID;
    ComponentID m_RenamingComponentID = NullComponentID;
    bool m_FocusedRenamingInput = false;
};
