#include "PreRequisites.h"
#include "TScriptAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

TEString TScriptAssetEditor::CreateDefaultTemplate(const TEString &name) const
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
}

void TScriptAssetEditor::OnInitVariables(EditorTab &tab, DualViewTabState &state)
{
    (void)tab;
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
}

void TScriptAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    DrawClassDefaults(tab, state);
}

void TScriptAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Scripting/TScriptIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(TScriptAssetEditor);
