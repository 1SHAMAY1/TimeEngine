#include "PreRequisites.h"
#include "Editor/Panels/HistoryPanel.hpp"
#include "Layers/EditorLayer.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

HistoryPanel::HistoryPanel() {}

float HistoryPanel::ComputeNextAutoScrollY(float currentScrollY, bool autoScroll, bool stateChanged)
{
    return (autoScroll && stateChanged) ? 1000000.0f : currentScrollY;
}

void HistoryPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!m_Visible)
        return;

    WindowConfig wcfg;
    wcfg.Open = &m_Visible;
    if (ScopedWindow win{"Action History", wcfg})
    {
        const UITheme theme = TimeGUI::GetTheme();
        auto &history = EditorWorld::GetUndoHistory();
        const size_t cmdCount = history.Count();
        const size_t currIndex = history.Cursor();
        const bool canUndo = history.CanUndo();
        const bool canRedo = history.CanRedo();
        const TEString nextUndo = history.GetNextUndoLabel();
        const TEString nextRedo = history.GetNextRedoLabel();

        const bool stateChanged = (cmdCount != m_LastSeenCount || currIndex != m_LastSeenCursor);
        if (stateChanged)
        {
            if (m_AutoScroll && currIndex == 0)
                m_ScrollY = 0.0f;
            else
                m_ScrollY = ComputeNextAutoScrollY(m_ScrollY, m_AutoScroll, true);
            m_LastSeenCount = cmdCount;
            m_LastSeenCursor = currIndex;
        }

        if (ScopedRow toolbar{6.0f})
        {
            ButtonConfig undoCfg;
            undoCfg.Disabled = !canUndo;
            undoCfg.Tooltip = canUndo ? ("Undo: " + nextUndo + " (Ctrl+Z)") : TEString("Nothing to undo");
            if (TimeGUI::Button("Undo##HistUndo", undoCfg) && canUndo)
            {
                if (history.Undo() && editor)
                    editor->PruneInvalidSelection();
            }

            ButtonConfig redoCfg;
            redoCfg.Disabled = !canRedo;
            redoCfg.Tooltip = canRedo ? ("Redo: " + nextRedo + " (Ctrl+Y)") : TEString("Nothing to redo");
            if (TimeGUI::Button("Redo##HistRedo", redoCfg) && canRedo)
            {
                if (history.Redo() && editor)
                    editor->PruneInvalidSelection();
            }

            ButtonConfig clearCfg;
            clearCfg.Disabled = (cmdCount == 0);
            clearCfg.Tooltip =
                (cmdCount > 0) ? TEString("Clear recorded action history") : TEString("History is empty");
            if (TimeGUI::Button("Clear History##HistClear", clearCfg) && cmdCount > 0)
            {
                history.Clear();
                m_ScrollY = 0.0f;
            }

            TimeGUI::Checkbox("Auto-Scroll##HistAutoScroll", &m_AutoScroll);
            TimeGUI::TextMuted("(Actions: " + TEString::FromUInt64(cmdCount) +
                               " | Current: " + TEString::FromUInt64(currIndex) + ")");
        }

        TimeGUI::Separator();

        if (TimeGUI::BeginScrollView("HistoryItemList", UIDimension::Grow(), UIDimension::Grow(), &m_ScrollY))
        {
            const bool isInitialSelected = (currIndex == 0);
            if (TimeGUI::Selectable(" [Initial Scene State]##HistInit", isInitialSelected))
            {
                history.JumpToIndex(0);
                if (editor)
                    editor->PruneInvalidSelection();
            }

            const auto &entries = history.Entries();
            for (size_t i = 0; i < entries.Num(); ++i)
            {
                const auto &entry = entries[i];
                const bool isExecuted = (i < currIndex);
                const bool isCurrent = (i + 1 == currIndex);
                const TEString itemLabel = TEString::FromInt(static_cast<int>(i + 1)) + ". " + entry.Label +
                                           "##HistItem_" + TEString::FromInt(static_cast<int>(i));

                TimeGUI::PushID(static_cast<int>(i));
                if (ScopedRow itemRow{4.0f})
                {
                    if (isCurrent)
                        TimeGUI::TextColored(theme.Success, "-> ");
                    else if (isExecuted)
                        TimeGUI::TextColored(theme.TextPrimary, "   ");
                    else
                        TimeGUI::TextColored(theme.TextMuted, "   ");

                    if (!isExecuted)
                    {
                        UITheme undoneTheme = theme;
                        undoneTheme.TextPrimary = theme.TextMuted;
                        ScopedTheme dimScope(undoneTheme);
                        if (TimeGUI::Selectable(itemLabel, isCurrent))
                        {
                            history.JumpToIndex(i + 1);
                            if (editor)
                                editor->PruneInvalidSelection();
                        }
                    }
                    else
                    {
                        if (TimeGUI::Selectable(itemLabel, isCurrent))
                        {
                            history.JumpToIndex(i + 1);
                            if (editor)
                                editor->PruneInvalidSelection();
                        }
                    }
                }
                TimeGUI::PopID();
            }

            if (cmdCount == 0)
            {
                TimeGUI::TextMuted("No actions recorded yet.");
                TimeGUI::TextMuted("Edit entities, components, or transforms to populate.");
            }
            TimeGUI::EndScrollView();
        }
    }
}

bool HistoryPanel::OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    if (shortcutId == "Editor_Undo" || shortcutId == "Undo" || shortcutId == "Edit_Undo")
    {
        const bool ok = EditorWorld::GetUndoHistory().Undo();
        if (ok && editor)
            editor->PruneInvalidSelection();
        return ok;
    }
    if (shortcutId == "Editor_Redo" || shortcutId == "Redo" || shortcutId == "Edit_Redo")
    {
        const bool ok = EditorWorld::GetUndoHistory().Redo();
        if (ok && editor)
            editor->PruneInvalidSelection();
        return ok;
    }
    return false;
}

static EditorPanelComponent BuildHistoryPanelDesc()
{
    auto panel = CreateRef<HistoryPanel>();
    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = true;
    desc.ManagesOwnWindow = true;
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.OnShortcutFn = [panel](const TEString &sc, TERef<EditorLayer> ed) { return panel->OnShortcut(sc, ed); };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(HistoryPanel, BuildHistoryPanelDesc);
