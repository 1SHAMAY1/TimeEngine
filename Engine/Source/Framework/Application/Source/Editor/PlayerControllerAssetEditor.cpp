#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EngineTypes/TEMap.hpp"
#include "InputMappingContext.hpp"
#include "PlayerControllerAsset.hpp"
#include "TimeGUI.hpp"

static TEMap<TEString, TERef<PlayerControllerAsset>> &GetPlayerControllerEditorAssets()
{
    static TEMap<TEString, TERef<PlayerControllerAsset>> s_Assets;
    return s_Assets;
}

static TERef<PlayerControllerAsset> GetOrCreatePlayerControllerAsset(AssetEditorTabComponent &tab)
{
    auto &assets = GetPlayerControllerEditorAssets();
    if (auto *existing = assets.Find(tab.AssetPath); existing && *existing)
        return *existing;

    auto asset = CreateRef<PlayerControllerAsset>();
    if (!tab.AssetPath.IsEmpty())
        asset->LoadFromFile(tab.AssetPath);
    assets[tab.AssetPath] = asset;
    return asset;
}

static AssetEditorDescriptorComponent BuildPlayerControllerEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "PlayerController";
    cfg.Category = "Gameplay";
    cfg.Description = "TScript-driven player controller asset";
    cfg.IconKey = "Assets/Gameplay/PlayerControllerIcon";
    cfg.ReflectedClassName = "PlayerControllerAsset";
    cfg.DefaultParentClassName = "PlayerControllerAsset";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = true;
    cfg.HasPreview = false;
    cfg.AllowClassDeclInCode = false;
    cfg.AllowTopLevelVarInCode = false;

    cfg.GetClassDefaultsDataFn = [](AssetEditorTabComponent &tab) -> void *
    { return GetOrCreatePlayerControllerAsset(tab).get(); };
    cfg.GetAssetComponentContainerFn = [](AssetEditorTabComponent &tab) -> AssetComponentContainer *
    {
        auto asset = GetOrCreatePlayerControllerAsset(tab);
        return asset ? &asset->GetComponents() : nullptr;
    };
    cfg.LoadSourceFn = [](AssetEditorTabComponent &tab, TEString &outSource) -> bool
    {
        auto asset = GetOrCreatePlayerControllerAsset(tab);
        if (asset && !asset->GetSourceText().IsEmpty())
        {
            outSource = asset->GetSourceText();
            return true;
        }
        return false;
    };
    cfg.SaveSourceFn = [](AssetEditorTabComponent &tab, const TEString &source) -> bool
    {
        auto asset = GetOrCreatePlayerControllerAsset(tab);
        if (!asset || tab.AssetPath.IsEmpty())
            return false;
        asset->SetSourceText(source);
        return asset->SaveToFile(tab.AssetPath);
    };
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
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
    };
    cfg.OnInitPreviewSceneFn = [](AssetEditorTabComponent &, DualViewTabState &state)
    {
        state.SelectedComponentClass = "";
        DualViewTrait::AppendOutputLog(state, "[PlayerController] Ready");
    };
    cfg.OnInitVariablesFn = [](AssetEditorTabComponent &, DualViewTabState &state)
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
    cfg.OnQueryPinChoicesFn = [](AssetEditorTabComponent &tab, DualViewTabState &state, const GraphNode &node,
                                 const TEString &pinName, const TEString &) -> TEArray<TEString>
    {
        TEArray<TEString> choices;
        if (node.Kind != EGraphNodeKind::Operator)
            return choices;
        if (node.Operator != "==" && node.Operator != "!=")
            return choices;
        // Detect if sibling pin on this comparison operator comes from actionName
        bool comparesActionName = (pinName.ToLower().Contains("action"));
        if (!comparesActionName)
        {
            for (size_t i = 0; i < node.Inputs.Num(); ++i)
            {
                if (const GraphLink *l = state.GraphEditor.GetIncomingLink(node.Id, node.Inputs[i].Id))
                {
                    if (const GraphPin *srcPin = state.GraphEditor.FindPin(l->FromNodeId, l->FromPinId))
                        if (srcPin->Name.ToLower().Contains("action"))
                            comparesActionName = true;
                }
            }
        }
        if (!comparesActionName)
            return choices;

        auto pcAsset = GetOrCreatePlayerControllerAsset(tab);
        if (pcAsset && !pcAsset->GetMappingContextPath().IsEmpty())
        {
            InputMappingContext ctx;
            if (InputMappingContext::LoadFromFile(ctx, pcAsset->GetMappingContextPath()))
            {
                TESet<TEString> seen;
                for (size_t i = 0; i < ctx.Mappings.Num(); ++i)
                {
                    const TEString &aName = ctx.Mappings[i].Action.Name;
                    if (!aName.IsEmpty() && !seen.Contains(aName))
                    {
                        seen.Add(aName);
                        choices.Add(aName);
                    }
                }
            }
        }
        if (!choices.IsEmpty())
            choices.Add("Custom...");
        return choices;
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerControllerIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetPlayerControllerEditorAssets().Remove(assetPath);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(PlayerController, BuildPlayerControllerEditorDesc)
