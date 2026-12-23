#include "PreRequisites.h"
#include "StateTreeAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

void StateTreeAssetEditor::OnDrawCustomPanel(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "StateTree Hierarchy");
    TimeGUI::TextDisabled("Configure hierarchical states, tasks, and transitions for %s", tab.Title.c_str());
}

void StateTreeAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/AI/StateTreeIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(StateTreeAssetEditor);
