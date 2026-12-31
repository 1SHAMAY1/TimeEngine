#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MovementMode.hpp"
#include "TimeGUI.hpp"

static TEMap<TEString, TERef<MovementMode>> &GetMovementModeEditorAssets()
{
    static TEMap<TEString, TERef<MovementMode>> s_Assets;
    return s_Assets;
}

static TERef<MovementMode> GetOrCreateMovementModeAsset(AssetEditorTabComponent &tab)
{
    auto &assets = GetMovementModeEditorAssets();
    if (auto *existing = assets.Find(tab.AssetPath); existing && *existing)
        return *existing;

    auto asset = CreateRef<MovementMode>();
    if (!tab.AssetPath.IsEmpty())
        asset->LoadFromFile(tab.AssetPath);
    assets[tab.AssetPath] = asset;
    return asset;
}

static AssetEditorDescriptorComponent BuildMovementModeEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "MovementMode";
    cfg.Category = "Gameplay";
    cfg.Description = "TScript-driven movement mode asset";
    cfg.IconKey = "Assets/Gameplay/MovementModeIcon";
    cfg.ReflectedClassName = "MovementMode";
    cfg.DefaultParentClassName = "MovementMode";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = false;
    cfg.HasPreview = false;
    cfg.AllowClassDeclInCode = false;
    cfg.AllowTopLevelVarInCode = false;

    cfg.GetClassDefaultsDataFn = [](AssetEditorTabComponent &tab) -> void *
    { return GetOrCreateMovementModeAsset(tab).get(); };
    cfg.LoadSourceFn = [](AssetEditorTabComponent &tab, TEString &outSource) -> bool
    {
        auto asset = GetOrCreateMovementModeAsset(tab);
        if (asset && !asset->GetSourceText().IsEmpty())
        {
            outSource = asset->GetSourceText();
            return true;
        }
        return false;
    };
    cfg.SaveSourceFn = [](AssetEditorTabComponent &tab, const TEString &source) -> bool
    {
        auto asset = GetOrCreateMovementModeAsset(tab);
        if (!asset || tab.AssetPath.IsEmpty())
            return false;
        asset->SetSourceText(source);
        return asset->SaveToFile(tab.AssetPath);
    };
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        TEString s;
        s += "// MovementMode - " + name + "\n";
        s += "// Variables are declared in the Variables panel (Bottom-Left).\n\n";
        s += "on_enter_mode() {\n";
        s += "}\n\n";
        s += "on_exit_mode() {\n";
        s += "}\n\n";
        s += "simulation_tick(float dt) {\n";
        s += "}\n";
        return s;
    };
    cfg.OnInitPreviewSceneFn = [](AssetEditorTabComponent &, DualViewTabState &state)
    { DualViewTrait::AppendOutputLog(state, "[MovementMode] Ready"); };
    cfg.OnInitVariablesFn = [](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        if (!state.Variables.IsEmpty())
            return;

        auto asset = GetOrCreateMovementModeAsset(tab);
        if (asset && !asset->GetVariables().IsEmpty())
        {
            for (const auto &kv : asset->GetVariables())
            {
                DualViewVariable var;
                var.Name = kv.first;
                if (kv.second.IsBool())
                {
                    var.TypeName = "bool";
                    var.Value = DataPropertyValue::CreateDefaultForType("bool");
                    var.Value.BoolVal = kv.second.AsBool();
                }
                else if (kv.second.IsNumber())
                {
                    var.TypeName = "float";
                    var.Value = DataPropertyValue::CreateDefaultForType("float");
                    var.Value.FloatVal = static_cast<float>(kv.second.AsNumber());
                }
                else if (kv.second.IsString())
                {
                    var.TypeName = "string";
                    var.Value = DataPropertyValue::CreateDefaultForType("string");
                    var.Value.SetStringVal(kv.second.AsString());
                }
                else if (kv.second.IsVec2())
                {
                    var.TypeName = "Vector2";
                    var.Value = DataPropertyValue::CreateDefaultForType("Vector2");
                    var.Value.Vec2Val = kv.second.AsVec2();
                }
                else
                {
                    continue;
                }
                state.Variables.Add(var);
            }
            return;
        }

        DualViewVariable maxSpeed;
        maxSpeed.Name = "MaxSpeed";
        maxSpeed.TypeName = "float";
        maxSpeed.Value = DataPropertyValue::CreateDefaultForType("float");
        maxSpeed.Value.FloatVal = 300.0f;
        state.Variables.Add(maxSpeed);

        DualViewVariable acceleration;
        acceleration.Name = "Acceleration";
        acceleration.TypeName = "float";
        acceleration.Value = DataPropertyValue::CreateDefaultForType("float");
        acceleration.Value.FloatVal = 1200.0f;
        state.Variables.Add(acceleration);
    };
    cfg.OnVariablesChangedFn = [](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        auto asset = GetOrCreateMovementModeAsset(tab);
        if (!asset)
            return;

        auto &vars = asset->GetVariablesMutable();
        vars.Clear();

        for (const auto &v : state.Variables)
        {
            if (v.Name.IsEmpty())
                continue;

            if (v.TypeName == "bool")
                vars[v.Name] = TScriptValue::Bool(v.Value.BoolVal);
            else if (v.TypeName == "int")
                vars[v.Name] = TScriptValue::Number(static_cast<double>(v.Value.IntVal));
            else if (v.TypeName == "float")
                vars[v.Name] = TScriptValue::Number(static_cast<double>(v.Value.FloatVal));
            else if (v.TypeName == "string")
                vars[v.Name] = TScriptValue::String(v.Value.GetStringVal());
            else if (v.TypeName == "Vector2")
                vars[v.Name] = TScriptValue::Vec2(v.Value.Vec2Val);
        }
    };
    cfg.OnDrawBottomRightFn = [cfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    { DualViewTrait::DrawClassDefaults(tab, state, cfg); };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/MovementModeIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetMovementModeEditorAssets().Remove(assetPath);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(MovementMode, BuildMovementModeEditorDesc)
