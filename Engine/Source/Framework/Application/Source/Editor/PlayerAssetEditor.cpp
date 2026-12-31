#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EngineTypes/TEMap.hpp"
#include "PlayerAsset.hpp"
#include "TimeGUI.hpp"

static TEMap<TEString, TERef<PlayerAsset>> &GetPlayerEditorAssets()
{
    static TEMap<TEString, TERef<PlayerAsset>> s_Assets;
    return s_Assets;
}

static TERef<PlayerAsset> GetOrCreatePlayerAsset(AssetEditorTabComponent &tab)
{
    auto &assets = GetPlayerEditorAssets();
    if (auto *existing = assets.Find(tab.AssetPath); existing && *existing)
        return *existing;

    auto asset = CreateRef<PlayerAsset>();
    if (!tab.AssetPath.IsEmpty())
        asset->LoadFromFile(tab.AssetPath);
    assets[tab.AssetPath] = asset;
    return asset;
}

static AssetEditorDescriptorComponent BuildPlayerEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "Player";
    cfg.Category = "Gameplay";
    cfg.Description = "TScript-driven playable character asset";
    cfg.IconKey = "Assets/Gameplay/PlayerIcon";
    cfg.ReflectedClassName = "PlayerAsset";
    cfg.DefaultParentClassName = "PlayerAsset";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = true;
    cfg.HasPreview = true;
    cfg.AllowClassDeclInCode = false;
    cfg.AllowTopLevelVarInCode = false;

    cfg.GetClassDefaultsDataFn = [](AssetEditorTabComponent &tab) -> void *
    { return GetOrCreatePlayerAsset(tab).get(); };
    cfg.GetAssetComponentContainerFn = [](AssetEditorTabComponent &tab) -> AssetComponentContainer *
    {
        auto asset = GetOrCreatePlayerAsset(tab);
        return asset ? &asset->GetComponents() : nullptr;
    };
    cfg.LoadSourceFn = [](AssetEditorTabComponent &tab, TEString &outSource) -> bool
    {
        auto asset = GetOrCreatePlayerAsset(tab);
        if (asset && !asset->GetSourceText().IsEmpty())
        {
            outSource = asset->GetSourceText();
            return true;
        }
        return false;
    };
    cfg.SaveSourceFn = [](AssetEditorTabComponent &tab, const TEString &source) -> bool
    {
        auto asset = GetOrCreatePlayerAsset(tab);
        if (!asset || tab.AssetPath.IsEmpty())
            return false;
        asset->SetSourceText(source);
        return asset->SaveToFile(tab.AssetPath);
    };
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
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
    };
    cfg.OnInitPreviewSceneFn = [](AssetEditorTabComponent &, DualViewTabState &state)
    {
        state.SelectedComponentClass = "";
        DualViewTrait::AppendOutputLog(state, "[Player] Ready");
    };
    cfg.OnInitVariablesFn = [](AssetEditorTabComponent &, DualViewTabState &state)
    {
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
    };
    cfg.OnDrawPreviewFn = [](AssetEditorTabComponent &tab, DualViewTabState &state)
    { DualViewTrait::DrawECSViewportPreview(tab, state, "2D Character Preview", 150.0f); };
    cfg.OnDrawBottomRightFn = [cfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        if (!state.SelectedComponentClass.IsEmpty())
        {
            DualViewTrait::DrawSelectedComponentInspector(tab, state, cfg);
            return;
        }
        DualViewTrait::DrawClassDefaults(tab, state, cfg);
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetPlayerEditorAssets().Remove(assetPath);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(Player, BuildPlayerEditorDesc)
