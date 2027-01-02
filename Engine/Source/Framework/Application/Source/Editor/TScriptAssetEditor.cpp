#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

static AssetEditorDescriptorComponent BuildTScriptEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "TScript";
    cfg.Category = "Scripting";
    cfg.Description = "TScript gameplay script asset";
    cfg.IconKey = "Assets/Data/TScriptIcon";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = false;
    cfg.HasPreview = false;
    cfg.AllowClassDeclInCode = false;
    cfg.AllowTopLevelVarInCode = false;

    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        TEString s;
        s += "// TScript - " + name + "\n";
        s += "// Variables are declared in the Variables panel (Bottom-Left).\n\n";
        s += "on_ready() {\n";
        s += "    // Runs once when the entity enters the scene\n";
        s += "}\n\n";
        s += "on_update(dt) {\n";
        s += "    if (not Enabled) {\n";
        s += "        return\n";
        s += "    }\n";
        s += "    // Per-frame deterministic gameplay logic\n";
        s += "}\n";
        return s;
    };

    cfg.OnInitVariablesFn = [](AssetEditorTabComponent &, DualViewTabState &state)
    {
        if (!state.Variables.IsEmpty())
            return;

        DualViewVariable speed;
        speed.Name = "Speed";
        speed.TypeName = "float";
        speed.Value = DataPropertyValue::CreateDefaultForType("float");
        speed.Value.FloatVal = 100.0f;
        state.Variables.Add(speed);

        DualViewVariable enabled;
        enabled.Name = "Enabled";
        enabled.TypeName = "bool";
        enabled.Value = DataPropertyValue::CreateDefaultForType("bool");
        enabled.Value.BoolVal = true;
        state.Variables.Add(enabled);
    };

    cfg.OnDrawBottomRightFn = [cfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    { DualViewTrait::DrawClassDefaults(tab, state, cfg); };

    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/TScriptIcon", min, max); };

    return DualViewTrait::BuildDescriptor(cfg);
}

TE_REGISTER_ASSET_EDITOR_EXT(TScript, BuildTScriptEditorDesc)
