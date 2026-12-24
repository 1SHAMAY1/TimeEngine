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
    class TComponent *m_SelectedComponent = nullptr;
    Entity m_SelectedToAddComponent;
    bool m_ShouldOpenAddComponentPopup = false;
    class TComponent *m_ComponentParentForAdd = nullptr;
    class TComponent *m_RenamingComponent = nullptr;
    bool m_FocusedRenamingInput = false;
};
