#pragma once
#include "Editor/Panels/IEditorPanel.hpp"
#include "Editor/History/EditorCommandHistory.hpp"

class TE_API HistoryPanel : public IEditorPanel
{
public:
    HistoryPanel();
    virtual ~HistoryPanel() override = default;

    TEString GetID() const override { return "ActionHistory"; }
    TEString GetTitle() const override { return "Action History"; }
    bool IsDefaultOpen() const override { return true; }
    EDockLocation GetDefaultDockLocation() const override { return EDockLocation::Bottom; }
    int GetDefaultDockPriority() const override { return 30; }

    void OnTimeGUIRender(TERef<EditorLayer> editor) override;
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor) override;

private:
    bool m_AutoScroll = true;
};
