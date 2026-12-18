#include "PreRequisites.h"
#include "Editor/Panels/HistoryPanel.hpp"
#include "Layers/EditorLayer.hpp"
#include "TimeGUI.hpp"

HistoryPanel::HistoryPanel() : IEditorPanel("History")
{
}

void HistoryPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!m_Visible)
        return;

    TimeGUI::Begin("Action History", &m_Visible);

    auto &history = EditorCommandHistory::Get();
    size_t cmdCount = history.GetCommandCount();
    size_t currIndex = history.GetCurrentIndex();

    // Top Controls Toolbar
    if (TimeGUI::Button("Undo##HistUndo"))
    {
        history.Undo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Redo##HistRedo"))
    {
        history.Redo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Clear History##HistClear"))
    {
        history.Clear();
    }
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Actions: %zu | Current: %zu)", cmdCount, currIndex);

    TimeGUI::Separator();

    // History Item List
    TimeGUI::BeginChild("HistoryItemList", TEVector2(0, 0), false);

    // Initial state entry
    bool isInitialSelected = (currIndex == 0);
    if (TimeGUI::Selectable(" [Initial Scene State]##HistInit", isInitialSelected))
    {
        history.JumpToIndex(0);
    }

    const auto &commands = history.GetCommands();
    for (size_t i = 0; i < commands.Num(); ++i)
    {
        const auto &cmd = commands[i];
        if (!cmd)
            continue;

        bool isExecuted = (i < currIndex);
        bool isCurrent = (i + 1 == currIndex);

        TEString desc = cmd->GetDescription();
        TEString itemLabel = TEString::FromInt(static_cast<int>(i + 1)) + ". " + desc;

        if (isCurrent)
        {
            TimeGUI::TextColored(TEVector4(0.3f, 0.85f, 0.4f, 1.0f), "-> ");
            TimeGUI::SameLine();
        }
        else if (isExecuted)
        {
            TimeGUI::TextColored(TEVector4(0.85f, 0.85f, 0.85f, 1.0f), "   ");
            TimeGUI::SameLine();
        }
        else
        {
            TimeGUI::TextColored(TEVector4(0.45f, 0.45f, 0.45f, 1.0f), "   ");
            TimeGUI::SameLine();
        }

        if (TimeGUI::Selectable(itemLabel.c_str(), isCurrent))
        {
            history.JumpToIndex(i + 1);
        }
    }

    TimeGUI::EndChild();
    TimeGUI::End();
}

bool HistoryPanel::OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    if (shortcutId == "Editor_Undo" || shortcutId == "Undo" || shortcutId == "Edit_Undo")
    {
        return EditorCommandHistory::Get().Undo();
    }
    if (shortcutId == "Editor_Redo" || shortcutId == "Redo" || shortcutId == "Edit_Redo")
    {
        return EditorCommandHistory::Get().Redo();
    }
    return false;
}

TE_REGISTER_EDITOR_PANEL(HistoryPanel);
