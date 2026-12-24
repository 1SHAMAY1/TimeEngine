#include "PreRequisites.h"
#include "PlayerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

TERef<PlayerAsset> PlayerAssetEditor::GetOrCreateAsset(EditorTab &tab)
{
    auto *existing = m_Assets.Find(tab.AssetPath);
    if (existing && *existing)
    {
        return *existing;
    }
    auto asset = CreateRef<PlayerAsset>();
    if (!tab.AssetPath.IsEmpty())
    {
        asset->LoadFromFile(tab.AssetPath);
    }
    m_Assets[tab.AssetPath] = asset;
    return asset;
}

Asset *PlayerAssetEditor::GetClassDefaultsAsset(EditorTab &tab) { return GetOrCreateAsset(tab).get(); }

AssetComponentContainer *PlayerAssetEditor::GetAssetComponentContainer(EditorTab &tab)
{
    auto asset = GetOrCreateAsset(tab);
    return asset ? &asset->GetComponents() : nullptr;
}

bool PlayerAssetEditor::LoadSource(EditorTab &tab, TEString &outSource)
{
    auto asset = GetOrCreateAsset(tab);
    if (asset && !asset->GetSourceText().IsEmpty())
    {
        outSource = asset->GetSourceText();
        return true;
    }
    return false;
}

bool PlayerAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    auto asset = GetOrCreateAsset(tab);
    if (!asset || tab.AssetPath.IsEmpty())
        return false;

    asset->SetSourceText(source);
    return asset->SaveToFile(tab.AssetPath);
}

TEString PlayerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString s;
    s += "// Player - " + name + "\n";
    s += "// Variables are declared in the Variables panel (Bottom-Left).\n";
    s += "// ECS components (PlayerMovementComponent2D, CapsuleColliderComponent, etc.) are managed in the ECS "
         "Hierarchy (Top-Left).\n\n";
    s += "on_ready() {\n";
    s += "    Health = MaxHealth;\n";
    s += "}\n\n";
    s += "on_update(float dt) {\n";
    s += "    // Deterministic per-tick gameplay logic\n";
    s += "}\n\n";
    s += "on_collision(other) {\n";
    s += "    // Handle ground contact, pickups, or damage\n";
    s += "}\n";
    return s;
}

void PlayerAssetEditor::OnInitPreviewScene(EditorTab &tab, DualViewTabState &state)
{
    (void)tab;
    state.SelectedComponentClass = "";
    AppendOutputLog(state, "[Player] Ready");
}

void PlayerAssetEditor::OnInitVariables(EditorTab &tab, DualViewTabState &state)
{
    (void)tab;
    if (!state.Variables.IsEmpty())
        return;

    DualViewVariable maxHealth;
    maxHealth.Name = "MaxHealth";
    maxHealth.TypeName = "float";
    maxHealth.Value = DataPropertyValue::CreateDefaultForType("float");
    maxHealth.Value.FloatVal = 100.0f;
    state.Variables.Add(maxHealth);

    DualViewVariable health;
    health.Name = "Health";
    health.TypeName = "float";
    health.Value = DataPropertyValue::CreateDefaultForType("float");
    health.Value.FloatVal = 100.0f;
    state.Variables.Add(health);

    DualViewVariable isGrounded;
    isGrounded.Name = "IsGrounded";
    isGrounded.TypeName = "bool";
    isGrounded.Value = DataPropertyValue::CreateDefaultForType("bool");
    isGrounded.Value.BoolVal = true;
    state.Variables.Add(isGrounded);
}

void PlayerAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    DrawECSViewportPreview(tab, state, "2D Character Preview", 150.0f);
}

void PlayerAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    if (!state.SelectedComponentClass.IsEmpty())
    {
        DrawSelectedComponentInspector(tab, state);
        return;
    }

    DrawClassDefaults(tab, state);
}

void PlayerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(PlayerAssetEditor);
