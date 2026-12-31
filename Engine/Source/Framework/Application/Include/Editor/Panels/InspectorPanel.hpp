#pragma once
#include "EntityManager.hpp"
#include "Editor/ECS/EditorWorld.hpp"

class TE_API InspectorPanel
{
public:
    InspectorPanel();
    TEString GetID() const { return "Inspector"; }
    TEString GetTitle() const { return "Properties"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsDefaultOpen() const { return true; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::RightBottom; }
    int GetDefaultDockPriority() const { return 10; }
    void RequestOpenAddComponentForCapture() { m_AddComponentCaptureStage = 2; }
    void ClearAddComponentCapture()
    {
        m_AddComponentCaptureStage = 0;
        m_ShouldOpenAddComponentPopup = false;
    }
    void OnTimeGUIRender(TERef<EditorLayer> editor);

private:
    bool m_Visible = true;
    TERef<class UISearchBar> m_SearchBar;
    TEString m_AddComponentFilter;
    TEString m_AddComponentCategory = "All";
    bool m_ShowAddComponentFilters = false;
    ComponentID m_SelectedComponentID = NullComponentID;
    Entity m_SelectedToAddComponent;
    bool m_ShouldOpenAddComponentPopup = false;
    int32_t m_AddComponentCaptureStage = 0;
    TEVector2 m_LastAddComponentAnchor = TEVector2(920.0f, 380.0f);
    ComponentID m_ComponentParentForAddID = NullComponentID;
    ComponentID m_RenamingComponentID = NullComponentID;
    bool m_FocusedRenamingInput = false;
};
