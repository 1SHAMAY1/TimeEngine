#pragma once
#include "Editor/Panels/IEditorPanel.hpp"

class TE_API PluginsPanel : public IEditorPanel
{
public:
    PluginsPanel();
    TEString GetID() const override { return "Plugins"; }
    TEString GetTitle() const override { return "Plugins"; }
    bool IsWindowMenuExposed() const override { return false; }
    bool IsDefaultOpen() const override { return false; }
    EDockLocation GetDefaultDockLocation() const override { return EDockLocation::None; }
    void OnTimeGUIRender(TERef<EditorLayer> editor) override;

private:
    TERef<class UISearchBar> m_SearchBar;
};
