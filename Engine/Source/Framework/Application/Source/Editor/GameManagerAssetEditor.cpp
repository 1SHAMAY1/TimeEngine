#include "PreRequisites.h"
#include "GameManagerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

TERef<GameManagerAsset> GameManagerAssetEditor::GetOrCreateAsset(EditorTab &tab)
{
    auto *existing = m_Assets.Find(tab.AssetPath);
    if (existing && *existing)
    {
        return *existing;
    }
    auto asset = CreateRef<GameManagerAsset>();
    if (!tab.AssetPath.IsEmpty())
    {
        asset->LoadFromFile(tab.AssetPath);
    }
    m_Assets[tab.AssetPath] = asset;
    return asset;
}

Asset *GameManagerAssetEditor::GetClassDefaultsAsset(EditorTab &tab)
{
    return GetOrCreateAsset(tab).get();
}

AssetComponentContainer *GameManagerAssetEditor::GetAssetComponentContainer(EditorTab &tab)
{
    auto asset = GetOrCreateAsset(tab);
    return asset ? &asset->GetComponents() : nullptr;
}

bool GameManagerAssetEditor::LoadSource(EditorTab &tab, TEString &outSource)
{
    auto asset = GetOrCreateAsset(tab);
    if (asset && !asset->GetSourceText().IsEmpty())
    {
        outSource = asset->GetSourceText();
        return true;
    }
    return false;
}

bool GameManagerAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    auto asset = GetOrCreateAsset(tab);
    if (!asset || tab.AssetPath.IsEmpty())
        return false;

    asset->SetSourceText(source);
    return asset->SaveToFile(tab.AssetPath);
}

TEString GameManagerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString s;
    s += "// GameManager - " + name + "\n";
    s += "// Variables are declared in the Variables panel (Bottom-Left).\n";
    s += "// ECS components are managed in the ECS Hierarchy (Top-Left).\n\n";
    s += "on_ready() {\n";
    s += "    Score = 0;\n";
    s += "}\n\n";
    s += "on_update(dt) {\n";
    s += "    if (MatchDuration > 0.0) {\n";
    s += "        MatchDuration = MatchDuration - dt;\n";
    s += "    }\n";
    s += "}\n";
    return s;
}

void GameManagerAssetEditor::OnInitPreviewScene(EditorTab &tab, DualViewTabState &state)
{
    // Starts with Root only (no self-referential GameManagerComponent)
    state.SelectedComponentClass = "";
    AppendOutputLog(state, "[GameManager] Ready");
}

void GameManagerAssetEditor::OnInitVariables(EditorTab &tab, DualViewTabState &state)
{
    if (!state.Variables.IsEmpty())
        return;

    DualViewVariable matchDuration;
    matchDuration.Name = "MatchDuration";
    matchDuration.TypeName = "float";
    matchDuration.Value = DataPropertyValue::CreateDefaultForType("float");
    matchDuration.Value.FloatVal = 180.0f;
    state.Variables.Add(matchDuration);

    DualViewVariable score;
    score.Name = "Score";
    score.TypeName = "int";
    score.Value = DataPropertyValue::CreateDefaultForType("int");
    score.Value.IntVal = 0;
    state.Variables.Add(score);
}

void GameManagerAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    if (!state.SelectedComponentClass.IsEmpty())
    {
        DrawSelectedComponentInspector(tab, state);
        return;
    }

    DrawClassDefaults(tab, state);
}

void GameManagerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/GameManagerIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(GameManagerAssetEditor);
