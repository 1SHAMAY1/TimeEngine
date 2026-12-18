#pragma once
#include "DualViewAssetEditor.hpp"
#include "EditorUtils.hpp"
#include "MovementMode.hpp"
#include "TScriptParser.hpp"
#include "AssetEditorRegistry.hpp"
#include "Reflection/TEReflection.hpp"
#include "TimeGUI.hpp"

class MovementModeAssetEditor : public DualViewAssetEditor
{
public:
    MovementModeAssetEditor()
    {
        m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
    }
    virtual ~MovementModeAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MovementMode"; }
    virtual TEString GetAssetExtension() const override { return ".temovemode"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".temovemode"}; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Unified UE5 Mover-style Movement Mode asset (.temovemode).";
    }

protected:
    virtual TEString CreateDefaultTemplate(const TEString &assetName) const override
    {
        TEString out;
        out += "Name=" + assetName + "\n";
        out += "Var=MaxSpeed|number|8.0\n";
        out += "Var=Acceleration|number|30.0\n";
        out += "Var=Friction|number|12.0\n";
        out += "---SOURCE---\n";
        out += "class " + assetName + " : TComponent\n\n"
               "    on_ready() {\n"
               "        TE_CORE_INFO(\"MovementMode ready.\");\n"
               "    }\n\n"
               "    bool can_transition_to(string targetMode) {\n"
               "        return true;\n"
               "    }\n\n"
               "    on_update(float dt) {\n"
               "    }\n";
        return out;
    }

    virtual bool OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph) override
    {
        (void)outGraph;
        auto mode = DynamicCastRef<MovementMode>(tab.LoadedAsset);
        if (!mode)
        {
            mode = CreateRef<MovementMode>(tab.AssetPath.GetStem());
            tab.LoadedAsset = mode;
        }
        if (TEFileSystem::Exists(tab.AssetPath))
            mode->LoadFromFile(tab.AssetPath);

        outScript = mode->GetSourceText();
        return true;
    }

    virtual bool OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph) override
    {
        (void)inGraph;
        auto mode = DynamicCastRef<MovementMode>(tab.LoadedAsset);
        if (!mode)
            return false;
        mode->SetSourceText(inScript);
        return mode->SaveToFile(tab.AssetPath);
    }

    virtual void OnSyncScriptToAsset(EditorTab &tab, const TEString &script) override
    {
        if (auto mode = DynamicCastRef<MovementMode>(tab.LoadedAsset))
            mode->SetSourceText(script);
    }

    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override
    {
        (void)outGraph;
        TScriptDiagnostic diag;
        if (!TScriptParser::ValidateSource(inScript, &diag, nullptr))
        {
            outError = diag.message;
            return false;
        }
        return true;
    }

    virtual void OnDrawViewport(EditorTab &tab, const TEVector2 &size) override
    {
        auto mode = DynamicCastRef<MovementMode>(tab.LoadedAsset);
        TimeGUI::BeginChild("MovementModeViewport", size, true);
        TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "[ MovementMode Preview ]");
        if (mode)
        {
            TimeGUI::TextDisabled("Mode: %s | Vars: %d | Transitions: can_transition_to()",
                                  mode->GetName().c_str(),
                                  static_cast<int>(mode->GetVariables().Size()));
        }
        TimeGUI::EndChild();
    }

    virtual void OnDrawVarEdit(EditorTab &tab) override
    {
        auto mode = DynamicCastRef<MovementMode>(tab.LoadedAsset);
        if (!mode)
            return;

        // Build dynamic type list from core TScriptValue types + TEReflectionRegistry
        TEArray<TEString> typeNames = {"number", "bool", "string", "vec2"};
        for (const auto &clsKv : TEReflectionRegistry::Get().GetAllClasses())
        {
            typeNames.Add(clsKv.first);
        }

        if (m_NewVarTypeIdx >= static_cast<int>(typeNames.Size()))
            m_NewVarTypeIdx = 0;

        EditorUtils::DrawSectionHeader("Mode Variables");
        TimeGUI::SameLine();
        EditorUtils::DrawHelpMarker("Variables are stored as TScriptValue and synced with MovementMode.");
        TimeGUI::SetNextItemWidth(85.0f);
        TimeGUI::InputTextWithHint("##NewVarName", "Var name...", m_NewVarName);
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(75.0f);
        if (TimeGUI::BeginCombo("##NewVarType", typeNames[m_NewVarTypeIdx].c_str()))
        {
            for (size_t i = 0; i < typeNames.Size(); ++i)
            {
                bool selected = (m_NewVarTypeIdx == static_cast<int>(i));
                if (TimeGUI::Selectable(typeNames[i].c_str(), selected))
                    m_NewVarTypeIdx = static_cast<int>(i);
            }
            TimeGUI::EndCombo();
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("##AddVarBtn", TEVector2(22.0f, 20.0f)) && !m_NewVarName.IsEmpty())
        {
            const TEString &chosen = typeNames[m_NewVarTypeIdx];
            TScriptValue val;
            if (chosen == "number") val = TScriptValue::Number(0.0);
            else if (chosen == "bool") val = TScriptValue::Bool(false);
            else if (chosen == "vec2") val = TScriptValue::Vec2({0.0f, 0.0f});
            else val = TScriptValue::String("");

            mode->SetVar(m_NewVarName, val);
            m_NewVarName.Clear();
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath);
        }
        {
            TEVector2 bMin = TimeGUI::GetItemRectMin();
            TEVector2 bMax = TimeGUI::GetItemRectMax();
            TimeGUI::TimeGUIDrawList btnDl = TimeGUI::GetWindowDrawList();
            EditorUtils::DrawAddIcon(btnDl, TEVector2((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f), 10.0f,
                                     0xFFFFFFFF);
        }

        TEString removeVarName;
        for (auto &kv : mode->GetVariablesMutable())
        {
            auto &v = kv.second;
            TimeGUI::PushID(kv.first.c_str());
            TimeGUI::SetNextItemWidth(105.0f);
            if (v.IsNumber())
            {
                float f = static_cast<float>(v.numberVal);
                if (TimeGUI::DragFloat(kv.first.c_str(), &f, 0.1f))
                {
                    v.numberVal = static_cast<double>(f);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath);
                }
            }
            else if (v.IsBool())
            {
                if (TimeGUI::Checkbox(kv.first.c_str(), &v.boolVal))
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath);
            }
            else if (v.IsVec2())
            {
                if (TimeGUI::DragFloat2(kv.first.c_str(), &v.vec2Val.x, 0.1f))
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath);
            }
            else
            {
                if (TimeGUI::InputText(kv.first.c_str(), v.stringVal))
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath);
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("##DelVarBtn", TEVector2(20.0f, 18.0f)))
                removeVarName = kv.first;
            {
                TEVector2 bMin = TimeGUI::GetItemRectMin();
                TEVector2 bMax = TimeGUI::GetItemRectMax();
                TimeGUI::TimeGUIDrawList btnDl = TimeGUI::GetWindowDrawList();
                EditorUtils::DrawCrossIcon(btnDl, TEVector2((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f), 9.0f,
                                           0xFF6666FF);
            }
            TimeGUI::PopID();
        }
        if (!removeVarName.IsEmpty())
        {
            mode->RemoveVar(removeVarName);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath);
        }

        EditorUtils::DrawSectionHeader("Transitions");
        TimeGUI::TextWrapped("Override can_transition_to(targetMode) in TScript.");
    }

private:
    TEString m_NewVarName;
    int m_NewVarTypeIdx = 0;
};
