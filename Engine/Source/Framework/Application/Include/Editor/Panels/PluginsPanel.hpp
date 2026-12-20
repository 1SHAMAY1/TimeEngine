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
    bool m_ShowCreateWizard = false;
    TEString m_NewPluginName = "MyGameplayPlugin";
    TEString m_NewPluginAuthor = "Creator";
    TEString m_NewPluginDesc = "Custom designer gameplay plugin";
    int m_NewPluginTypeIdx = 0; // 0 = Script, 1 = Content, 2 = Native
    bool m_IncludeStarterComp = true;
    TEString m_WizardStatusMsg;
};
