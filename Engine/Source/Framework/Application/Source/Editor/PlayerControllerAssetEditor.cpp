#include "PreRequisites.h"
#include "PlayerControllerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

TERef<PlayerControllerAsset> PlayerControllerAssetEditor::GetOrCreateAsset(EditorTab &tab)
{
    auto *existing = m_Assets.Find(tab.AssetPath);
    if (existing && *existing)
    {
        return *existing;
    }
    auto asset = CreateRef<PlayerControllerAsset>();
    if (!tab.AssetPath.IsEmpty())
    {
        asset->LoadFromFile(tab.AssetPath);
    }
    m_Assets[tab.AssetPath] = asset;
    return asset;
}

Asset *PlayerControllerAssetEditor::GetClassDefaultsAsset(EditorTab &tab)
{
    return GetOrCreateAsset(tab).get();
}

AssetComponentContainer *PlayerControllerAssetEditor::GetAssetComponentContainer(EditorTab &tab)
{
    auto asset = GetOrCreateAsset(tab);
    return asset ? &asset->GetComponents() : nullptr;
}

bool PlayerControllerAssetEditor::LoadSource(EditorTab &tab, TEString &outSource)
{
    auto asset = GetOrCreateAsset(tab);
    if (asset && !asset->GetSourceText().IsEmpty())
    {
        outSource = asset->GetSourceText();
        return true;
    }
    return false;
}

bool PlayerControllerAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    auto asset = GetOrCreateAsset(tab);
    if (!asset || tab.AssetPath.IsEmpty())
        return false;

    asset->SetSourceText(source);
    return asset->SaveToFile(tab.AssetPath);
}

TEString PlayerControllerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString s;
    s += "// PlayerController - " + name + "\n";
    s += "// Variables are declared in the Variables panel (Bottom-Left).\n";
    s += "// ECS components are managed in the ECS Hierarchy (Top-Left).\n\n";
    s += "on_ready() {\n";
    s += "    InputEnabled = true;\n";
    s += "}\n\n";
    s += "on_action(string actionName) {\n";
    s += "    if (actionName == \"Jump\") {\n";
    s += "        TE_CORE_INFO(\"Jump action triggered\");\n";
    s += "    }\n";
    s += "}\n";
    return s;
}

void PlayerControllerAssetEditor::OnInitPreviewScene(EditorTab &tab, DualViewTabState &state)
{
    state.SelectedComponentClass = "";
    AppendOutputLog(state, "[PlayerController] Ready");
}

void PlayerControllerAssetEditor::OnInitVariables(EditorTab &tab, DualViewTabState &state)
{
    if (!state.Variables.IsEmpty())
        return;

    DualViewVariable moveSpeed;
    moveSpeed.Name = "MoveSpeed";
    moveSpeed.TypeName = "float";
    moveSpeed.Value = DataPropertyValue::CreateDefaultForType("float");
    moveSpeed.Value.FloatVal = 250.0f;
    state.Variables.Add(moveSpeed);

    DualViewVariable inputEnabled;
    inputEnabled.Name = "InputEnabled";
    inputEnabled.TypeName = "bool";
    inputEnabled.Value = DataPropertyValue::CreateDefaultForType("bool");
    inputEnabled.Value.BoolVal = true;
    state.Variables.Add(inputEnabled);
}

void PlayerControllerAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    if (!state.SelectedComponentClass.IsEmpty())
    {
        DrawSelectedComponentInspector(tab, state);
        return;
    }

    DrawClassDefaults(tab, state);
}

void PlayerControllerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerControllerIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(PlayerControllerAssetEditor);
