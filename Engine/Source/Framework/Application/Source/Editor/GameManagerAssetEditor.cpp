#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EngineTypes/TEMap.hpp"
#include "GameManagerAsset.hpp"
#include "TimeGUI.hpp"

static TEMap<TEString, TERef<GameManagerAsset>> &GetGameManagerEditorAssets()
{
    static TEMap<TEString, TERef<GameManagerAsset>> s_Assets;
    return s_Assets;
}

static TERef<GameManagerAsset> GetOrCreateGameManagerAsset(AssetEditorTabComponent &tab)
{
    auto &assets = GetGameManagerEditorAssets();
    if (auto *existing = assets.Find(tab.AssetPath); existing && *existing)
        return *existing;

    auto asset = CreateRef<GameManagerAsset>();
    if (!tab.AssetPath.IsEmpty())
        asset->LoadFromFile(tab.AssetPath);
    assets[tab.AssetPath] = asset;
    return asset;
}

static AssetEditorDescriptorComponent BuildGameManagerEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "GameManager";
    cfg.Category = "Gameplay";
    cfg.Description = "TScript-driven game manager / rules asset";
    cfg.IconKey = "Assets/Gameplay/GameManagerIcon";
    cfg.ReflectedClassName = "GameManagerAsset";
    cfg.DefaultParentClassName = "GameManagerAsset";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = true;
    cfg.HasPreview = false;
    cfg.AllowClassDeclInCode = false;
    cfg.AllowTopLevelVarInCode = false;

    cfg.GetClassDefaultsDataFn = [](AssetEditorTabComponent &tab) -> void *
    { return GetOrCreateGameManagerAsset(tab).get(); };
    cfg.GetAssetComponentContainerFn = [](AssetEditorTabComponent &tab) -> AssetComponentContainer *
    {
        auto asset = GetOrCreateGameManagerAsset(tab);
        return asset ? &asset->GetComponents() : nullptr;
    };
    cfg.LoadSourceFn = [](AssetEditorTabComponent &tab, TEString &outSource) -> bool
    {
        auto asset = GetOrCreateGameManagerAsset(tab);
        if (asset && !asset->GetSourceText().IsEmpty())
        {
            outSource = asset->GetSourceText();
            return true;
        }
        return false;
    };
    cfg.SaveSourceFn = [](AssetEditorTabComponent &tab, const TEString &source) -> bool
    {
        auto asset = GetOrCreateGameManagerAsset(tab);
        if (!asset || tab.AssetPath.IsEmpty())
            return false;
        asset->SetSourceText(source);
        return asset->SaveToFile(tab.AssetPath);
    };
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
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
    };
    cfg.OnInitPreviewSceneFn = [](AssetEditorTabComponent &, DualViewTabState &state)
    {
        state.SelectedComponentClass = "";
        DualViewTrait::AppendOutputLog(state, "[GameManager] Ready");
    };
    cfg.OnInitVariablesFn = [](AssetEditorTabComponent &, DualViewTabState &state)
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
    };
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
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/GameManagerIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetGameManagerEditorAssets().Remove(assetPath);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(GameManager, BuildGameManagerEditorDesc)
