#include "PreRequisites.h"
#include "PlayerControllerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "GameManager.hpp"
#include "Project/Project.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(PlayerControllerAssetEditor)

namespace
{
    TEString FormatVarLine(const TEString &type, const TEString &name, const TEString &valStr)
    {
        TEString tScriptType = "float";
        if (type == "Int")
            tScriptType = "int";
        else if (type == "Bool")
            tScriptType = "bool";
        else if (type == "String")
            tScriptType = "string";
        return "    " + tScriptType + " " + name + " = " + valStr;
    }

    const char *ActionValueTypeToString(EInputActionValueType type)
    {
        switch (type)
        {
        case EInputActionValueType::Digital:
            return "Digital";
        case EInputActionValueType::Axis1D:
            return "Axis1D";
        case EInputActionValueType::Axis2D:
            return "Axis2D";
        default:
            return "Unknown";
        }
    }
} // namespace

PlayerControllerAssetEditor::PlayerControllerAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
}

void PlayerControllerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerControllerIcon", min, max);
}

TEString PlayerControllerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString className = name.IsEmpty() ? "GamePlayerController" : name;
    return "// TimeEngine PlayerController Script\n"
           "class " + className + " : TComponent\n\n"
           "    float move_speed = 250.00\n"
           "    bool input_enabled = true\n\n"
           "    on_ready() {\n"
           "        Controller.SetInputEnabled(input_enabled)\n"
           "    }\n\n"
           "    on_action(string actionName) {\n"
           "        if (actionName == \"Jump\") {\n"
           "            TE_CORE_INFO(\"Jump action triggered\")\n"
           "        }\n"
           "    }\n";
}

bool PlayerControllerAssetEditor::OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph)
{
    auto pcAsset = DynamicCastRef<PlayerControllerAsset>(tab.LoadedAsset);
    if (!pcAsset)
    {
        pcAsset = CreateRef<PlayerControllerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            pcAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = pcAsset;
    }

    outScript = pcAsset->GetSourceText();
    if (outScript.IsEmpty())
        OnGraphToScript(outGraph, outScript);

    ParseVarsFromScript(outScript);
    RefreshCachedMappingContext(pcAsset->GetMappingContextPath());
    (void)GameManager::Get().GetActiveController();
    return true;
}

bool PlayerControllerAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
    (void)inGraph;
    auto pcAsset = DynamicCastRef<PlayerControllerAsset>(tab.LoadedAsset);
    if (!pcAsset)
    {
        pcAsset = CreateRef<PlayerControllerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            pcAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = pcAsset;
    }

    pcAsset->SetSourceText(inScript);
    return pcAsset->SaveToFile(tab.AssetPath);
}

void PlayerControllerAssetEditor::OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript)
{
    if (auto pcAsset = DynamicCastRef<PlayerControllerAsset>(tab.LoadedAsset))
        pcAsset->SetSourceText(inScript);
    if (inScript != m_LastParsedScript)
        ParseVarsFromScript(inScript);
}

void PlayerControllerAssetEditor::RefreshCachedMappingContext(const TEString &path)
{
    if (path == m_CachedImcPath)
        return;

    m_CachedImcPath = path;
    m_CachedImc = nullptr;
    if (!path.IsEmpty() && TEFileSystem::Exists(path))
    {
        auto imc = CreateRef<InputMappingContext>();
        if (imc->LoadFromFile(path))
            m_CachedImc = imc;
    }
}

void PlayerControllerAssetEditor::ParseVarsFromScript(const TEString &script)
{
    m_LastParsedScript = script;
    m_Vars.Clear();

    TEArray<TEString> lines = script.Split('\n');
    int curDepth = 0;
    for (const auto &rawLine : lines)
    {
        TEString trimmed = rawLine.Trim();
        int openCount = 0;
        int closeCount = 0;
        for (size_t i = 0; i < trimmed.size(); ++i)
        {
            if (trimmed[i] == '{')
                openCount++;
            else if (trimmed[i] == '}')
                closeCount++;
        }

        if (curDepth == 0 && !trimmed.IsEmpty() && !trimmed.StartsWith("//") && !trimmed.StartsWith("class "))
        {
            TEString varType;
            TEString rest;
            if (trimmed.StartsWith("float "))
            {
                varType = "Float";
                rest = trimmed.Mid(6).Trim();
            }
            else if (trimmed.StartsWith("int "))
            {
                varType = "Int";
                rest = trimmed.Mid(4).Trim();
            }
            else if (trimmed.StartsWith("bool "))
            {
                varType = "Bool";
                rest = trimmed.Mid(5).Trim();
            }
            else if (trimmed.StartsWith("string "))
            {
                varType = "String";
                rest = trimmed.Mid(7).Trim();
            }

            if (!varType.IsEmpty())
            {
                size_t eqPos = rest.find('=');
                if (eqPos != TEString::npos)
                {
                    ControllerVar v;
                    v.Type = varType;
                    v.Name = rest.Mid(0, eqPos).Trim();
                    TEString valPart = rest.Mid(eqPos + 1).Trim();
                    if (valPart.EndsWith(";"))
                        valPart = valPart.Mid(0, valPart.size() - 1).Trim();

                    if (varType == "Float")
                        v.FloatVal = valPart.ToFloat();
                    else if (varType == "Int")
                        v.IntVal = valPart.ToInt();
                    else if (varType == "Bool")
                        v.BoolVal = (valPart == "true");
                    else if (varType == "String")
                    {
                        if (valPart.size() >= 2 && valPart.StartsWith("\"") && valPart.EndsWith("\""))
                            valPart = valPart.Mid(1, valPart.size() - 2);
                        v.StrVal = valPart;
                    }

                    if (!v.Name.IsEmpty())
                        m_Vars.Add(v);
                }
            }
        }

        curDepth += (openCount - closeCount);
        if (curDepth < 0)
            curDepth = 0;
    }
}

void PlayerControllerAssetEditor::SyncVarsToScript(EditorTab &tab)
{
    TEString currentScript = m_CodeEditor.GetText();
    TEArray<TEString> lines = currentScript.Split('\n');
    TEArray<TEString> outLines;

    int curDepth = 0;
    int classLineIdx = -1;
    bool insertedVars = false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        TEString trimmed = lines[i].Trim();
        int openCount = 0;
        int closeCount = 0;
        for (size_t c = 0; c < trimmed.size(); ++c)
        {
            if (trimmed[c] == '{')
                openCount++;
            else if (trimmed[c] == '}')
                closeCount++;
        }

        bool isVarLine = (curDepth == 0) &&
                         (trimmed.StartsWith("float ") || trimmed.StartsWith("int ") ||
                          trimmed.StartsWith("bool ") || trimmed.StartsWith("string ")) &&
                         (trimmed.find('=') != TEString::npos);

        if (!isVarLine)
        {
            if (trimmed.StartsWith("class ") && classLineIdx == -1)
                classLineIdx = static_cast<int>(outLines.size());
            outLines.Add(lines[i]);
        }

        curDepth += (openCount - closeCount);
        if (curDepth < 0)
            curDepth = 0;
    }

    TEArray<TEString> finalLines;
    for (size_t i = 0; i < outLines.size(); ++i)
    {
        finalLines.Add(outLines[i]);
        if (static_cast<int>(i) == classLineIdx && !insertedVars)
        {
            for (const auto &v : m_Vars)
            {
                TEString valStr = "0";
                if (v.Type == "Float")
                    valStr = TEString::FromFloat(v.FloatVal, 2);
                else if (v.Type == "Int")
                    valStr = TEString::FromInt(v.IntVal);
                else if (v.Type == "Bool")
                    valStr = v.BoolVal ? "true" : "false";
                else if (v.Type == "String")
                    valStr = "\"" + v.StrVal + "\"";

                finalLines.Add(FormatVarLine(v.Type, v.Name, valStr));
            }
            insertedVars = true;
        }
    }

    TEString rebuilt = TEString::Join(finalLines, "\n");
    m_LastParsedScript = rebuilt;
    m_CodeEditor.SetText(rebuilt);
    if (auto pcAsset = DynamicCastRef<PlayerControllerAsset>(tab.LoadedAsset))
        pcAsset->SetSourceText(rebuilt);
    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

void PlayerControllerAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    auto pcAsset = DynamicCastRef<PlayerControllerAsset>(tab.LoadedAsset);
    if (!pcAsset)
    {
        pcAsset = CreateRef<PlayerControllerAsset>();
        pcAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = pcAsset;
    }
    if (!pcAsset)
        return;

    RefreshCachedMappingContext(pcAsset->GetMappingContextPath());

    const float labelWidth = 112.0f;
    const float fieldStartX = 122.0f;

    // ── Input Mapping Context & Controls ─────────────────────────────────────
    EditorUtils::DrawSectionHeader("Input Mapping Context");

    TEString currentImc = pcAsset->GetMappingContextPath();
    TEString imcPreview = currentImc.IsEmpty() ? "[None]" : currentImc.GetFilename();

    TimeGUI::Text("Mapping (.teimc)");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    float availW = TimeGUI::GetContentRegionAvail().x;
    float browseW = 26.0f;
    TimeGUI::SetNextItemWidth(Max(80.0f, availW - browseW - 10.0f));
    if (TimeGUI::BeginCombo("##IMCCombo", imcPreview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", currentImc.IsEmpty()))
        {
            pcAsset->SetMappingContextPath("");
            RefreshCachedMappingContext("");
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> imcFiles = TEFileSystem::GetFiles(assetDir, ".teimc", true);
            for (const auto &filePath : imcFiles)
            {
                TEString filename = filePath.GetFilename();
                bool isSelected = (currentImc == filePath || currentImc == filename);
                if (TimeGUI::Selectable(filename.c_str(), isSelected))
                {
                    pcAsset->SetMappingContextPath(filePath);
                    RefreshCachedMappingContext(filePath);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
        }
        TimeGUI::EndCombo();
    }

    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("##BrowseIMC", "Assets/Core/FolderIcon", TEVector2(28.0f, 22.0f)))
    {
        EditorUtils::FileBrowserConfig cfg;
        cfg.Title = "Select Input Mapping Context (.teimc)";
        cfg.ActionButtonText = "Select";
        cfg.InitialDirectory = Project::GetAssetDirectory();
        cfg.FilterExtension = ".teimc";
        cfg.AllowFilenameInput = false;
        TEString assetPath = tab.AssetPath;
        EditorUtils::OpenFileBrowser(cfg, [this, pcAsset, assetPath](const TEString &selectedPath) {
            pcAsset->SetMappingContextPath(selectedPath);
            RefreshCachedMappingContext(selectedPath);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        });
    }

    // ── Controller Settings ──────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Controller Settings");

    TimeGUI::Text("Look At Cursor");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    bool lookAtCursor = pcAsset->GetEnableLookAtCursor();
    if (TimeGUI::Checkbox("##LookAtCursor", &lookAtCursor))
    {
        pcAsset->SetEnableLookAtCursor(lookAtCursor);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Text("Deadzone");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(Max(80.0f, TimeGUI::GetContentRegionAvail().x - 4.0f));
    float deadzone = pcAsset->GetDeadzone();
    if (TimeGUI::DragFloat("##Deadzone", &deadzone, 0.01f, 0.0f, 1.0f, "%.2f"))
    {
        pcAsset->SetDeadzone(deadzone);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    // ── Variables (Local Registry) ───────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Variables (Local Registry)");

    const char *varTypes[] = {"Float", "Int", "Bool", "String"};
    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::InputText("##NewCtrlVarName", m_NewVarName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(74.0f);
    if (TimeGUI::BeginCombo("##NewCtrlVarType", varTypes[m_NewVarTypeIdx]))
    {
        for (int t = 0; t < 4; ++t)
        {
            if (TimeGUI::Selectable(varTypes[t], m_NewVarTypeIdx == t))
                m_NewVarTypeIdx = t;
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::InvisibleButton("##AddCtrlVar", TEVector2(22.0f, 22.0f)))
    {
        if (!m_NewVarName.IsEmpty())
        {
            bool exists = false;
            for (const auto &v : m_Vars)
            {
                if (v.Name == m_NewVarName)
                {
                    exists = true;
                    break;
                }
            }
            if (!exists)
            {
                ControllerVar nv;
                nv.Name = m_NewVarName;
                nv.Type = varTypes[m_NewVarTypeIdx];
                m_Vars.Add(nv);
                SyncVarsToScript(tab);
            }
        }
    }
    {
        TEVector2 bMin = TimeGUI::GetItemRectMin();
        TEVector2 bMax = TimeGUI::GetItemRectMax();
        TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        unsigned int col = TimeGUI::IsItemHovered() ? 0xFF66FF88 : 0xFF44CC66;
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(center.x - 7.0f, center.y - 7.0f),
                                    TEVector2(center.x + 7.0f, center.y + 7.0f), col);
    }
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Add local TScript variable");

    bool varsChanged = false;
    int removeIdx = -1;
    const float iconColX = TimeGUI::GetWindowWidth() - 30.0f;
    const float inputW = Max(60.0f, iconColX - fieldStartX - 8.0f);

    for (size_t i = 0; i < m_Vars.size(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        auto &v = m_Vars[i];

        TEString displayLabel = v.Name;
        if (displayLabel.size() > 14)
            displayLabel = displayLabel.Mid(0, 12) + "..";
        TimeGUI::Text("%s", displayLabel.c_str());
        if (v.Name.size() > 14 && TimeGUI::IsItemHovered())
        {
            TEString tip = v.Name + " (" + v.Type + ")";
            TimeGUI::SetTooltip(tip.c_str());
        }

        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldStartX);

        if (v.Type == "Float")
        {
            TimeGUI::SetNextItemWidth(inputW);
            if (TimeGUI::DragFloat("##Val", &v.FloatVal, 0.1f, -10000.0f, 10000.0f, "%.2f"))
                varsChanged = true;
        }
        else if (v.Type == "Int")
        {
            TimeGUI::SetNextItemWidth(inputW);
            if (TimeGUI::DragInt("##Val", &v.IntVal, 1.0f, -100000, 100000))
                varsChanged = true;
        }
        else if (v.Type == "Bool")
        {
            if (TimeGUI::Checkbox("##Val", &v.BoolVal))
                varsChanged = true;
        }
        else if (v.Type == "String")
        {
            TimeGUI::SetNextItemWidth(inputW);
            if (TimeGUI::InputText("##Val", v.StrVal))
                varsChanged = true;
        }

        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(iconColX);
        if (TimeGUI::InvisibleButton("##DelCtrlVar", TEVector2(20.0f, 20.0f)))
            removeIdx = static_cast<int>(i);
        {
            TEVector2 bMin = TimeGUI::GetItemRectMin();
            TEVector2 bMax = TimeGUI::GetItemRectMax();
            TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            unsigned int col = TimeGUI::IsItemHovered() ? 0xFF6666FF : 0xFF4444CC;
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                        TEVector2(center.x + 6.0f, center.y + 6.0f), col);
        }
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Remove variable");

        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
    {
        m_Vars.RemoveAt(static_cast<size_t>(removeIdx));
        varsChanged = true;
    }

    if (varsChanged)
        SyncVarsToScript(tab);

    // ── Mapped Actions (.teimc Preview) ──────────────────────────────────────
    EditorUtils::DrawSectionHeader("Mapped Actions (.teimc)");
    if (!m_CachedImc)
    {
        TimeGUI::TextWrapped("Select a .teimc context above to inspect mapped actions.");
    }
    else if (m_CachedImc->Mappings.IsEmpty())
    {
        TimeGUI::TextDisabled("No actions mapped in %s.", m_CachedImc->ContextName.c_str());
    }
    else
    {
        TEArray<TEString> seenActions;
        for (const auto &m : m_CachedImc->Mappings)
        {
            if (m.Action.Name.IsEmpty())
                continue;
            bool alreadySeen = false;
            for (const auto &s : seenActions)
            {
                if (s == m.Action.Name)
                {
                    alreadySeen = true;
                    break;
                }
            }
            if (alreadySeen)
                continue;
            seenActions.Add(m.Action.Name);

            TimeGUI::Text("* %s", m.Action.Name.c_str());
            TimeGUI::SameLine();
            TimeGUI::SetCursorPosX(fieldStartX);
            TimeGUI::TextDisabled("[%s]", ActionValueTypeToString(m.Action.ValueType));
        }
    }
    (void)labelWidth;
}

void PlayerControllerAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    (void)graph;
    if (outScript.IsEmpty())
        outScript = CreateDefaultTemplate("GamePlayerController");
}

bool PlayerControllerAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    (void)outGraph;
    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(inScript, &diag))
    {
        outError = diag.message;
        return false;
    }
    return true;
}
