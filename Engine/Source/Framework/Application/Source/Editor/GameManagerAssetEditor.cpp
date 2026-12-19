#include "PreRequisites.h"
#include "GameManagerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "GameManager.hpp"
#include "Project/Project.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(GameManagerAssetEditor)

namespace
{
    TEString FormatGMVarLine(const TEString &type, const TEString &name, const TEString &valStr)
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
} // namespace

GameManagerAssetEditor::GameManagerAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
}

void GameManagerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/GameManagerIcon", min, max);
}

TEString GameManagerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString className = name.IsEmpty() ? "GameRuleManager" : name;
    return "// TimeEngine Game Manager Script\n"
           "class " + className + " : TComponent\n\n"
           "    int score = 0\n"
           "    float match_time = 120.00\n"
           "    bool is_paused = false\n\n"
           "    on_ready() {\n"
           "        GameManager.StartMatch()\n"
           "        TE_CORE_INFO(\"Game Manager initialized.\")\n"
           "    }\n\n"
           "    on_update(float dt) {\n"
           "    }\n";
}

bool GameManagerAssetEditor::OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph)
{
    auto gmAsset = DynamicCastRef<GameManagerAsset>(tab.LoadedAsset);
    if (!gmAsset)
    {
        gmAsset = CreateRef<GameManagerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            gmAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = gmAsset;
    }

    outScript = gmAsset->GetSourceText();
    if (outScript.IsEmpty())
        OnGraphToScript(outGraph, outScript);

    ParseVarsFromScript(outScript);
    (void)GameManager::Get().GetActiveController();
    return true;
}

bool GameManagerAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
    (void)inGraph;
    auto gmAsset = DynamicCastRef<GameManagerAsset>(tab.LoadedAsset);
    if (!gmAsset)
    {
        gmAsset = CreateRef<GameManagerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            gmAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = gmAsset;
    }

    gmAsset->SetSourceText(inScript);
    return gmAsset->SaveToFile(tab.AssetPath);
}

void GameManagerAssetEditor::OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript)
{
    if (auto gmAsset = DynamicCastRef<GameManagerAsset>(tab.LoadedAsset))
        gmAsset->SetSourceText(inScript);
    if (inScript != m_LastParsedScript)
        ParseVarsFromScript(inScript);
}

void GameManagerAssetEditor::ParseVarsFromScript(const TEString &script)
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
                    GameManagerVar v;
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

void GameManagerAssetEditor::SyncVarsToScript(EditorTab &tab)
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

                finalLines.Add(FormatGMVarLine(v.Type, v.Name, valStr));
            }
            insertedVars = true;
        }
    }

    TEString rebuilt = TEString::Join(finalLines, "\n");
    m_LastParsedScript = rebuilt;
    m_CodeEditor.SetText(rebuilt);
    if (auto gmAsset = DynamicCastRef<GameManagerAsset>(tab.LoadedAsset))
        gmAsset->SetSourceText(rebuilt);
    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

void GameManagerAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    auto gmAsset = DynamicCastRef<GameManagerAsset>(tab.LoadedAsset);
    if (!gmAsset)
    {
        gmAsset = CreateRef<GameManagerAsset>();
        gmAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = gmAsset;
    }
    if (!gmAsset)
        return;

    const float fieldStartX = 112.0f;
    const float browseW = 28.0f;

    // ── Gameplay Bindings ────────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Gameplay Bindings");

    // Player Asset (.teplayer)
    TEString currentPlayer = gmAsset->GetPlayerAssetPath();
    TEString playerPreview = currentPlayer.IsEmpty() ? "[None]" : currentPlayer.GetFilename();

    TimeGUI::Text("Player");
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Default Player asset (.teplayer)");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    float availW = TimeGUI::GetContentRegionAvail().x;
    TimeGUI::SetNextItemWidth(Max(80.0f, availW - browseW - 10.0f));
    if (TimeGUI::BeginCombo("##PlayerAssetCombo", playerPreview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", currentPlayer.IsEmpty()))
        {
            gmAsset->SetPlayerAssetPath("");
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> playerFiles = TEFileSystem::GetFiles(assetDir, ".teplayer", true);
            for (const auto &filePath : playerFiles)
            {
                TEString filename = filePath.GetFilename();
                bool isSelected = (currentPlayer == filePath || currentPlayer == filename);
                if (TimeGUI::Selectable(filename.c_str(), isSelected))
                {
                    gmAsset->SetPlayerAssetPath(filePath);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("##BrowsePlayer", "Assets/Core/FolderIcon", TEVector2(browseW, 22.0f)))
    {
        EditorUtils::FileBrowserConfig cfg;
        cfg.Title = "Select Default Player (.teplayer)";
        cfg.ActionButtonText = "Select";
        cfg.InitialDirectory = Project::GetAssetDirectory();
        cfg.FilterExtension = ".teplayer";
        cfg.AllowFilenameInput = false;
        TEString assetPath = tab.AssetPath;
        EditorUtils::OpenFileBrowser(cfg, [gmAsset, assetPath](const TEString &selectedPath) {
            gmAsset->SetPlayerAssetPath(selectedPath);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        });
    }

    // Controller Asset (.tecontroller)
    TEString currentPC = gmAsset->GetControllerAssetPath();
    TEString pcPreview = currentPC.IsEmpty() ? "[None]" : currentPC.GetFilename();

    TimeGUI::Text("Controller");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    availW = TimeGUI::GetContentRegionAvail().x;
    TimeGUI::SetNextItemWidth(Max(80.0f, availW - browseW - 10.0f));
    if (TimeGUI::BeginCombo("##ControllerAssetCombo", pcPreview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", currentPC.IsEmpty()))
        {
            gmAsset->SetControllerAssetPath("");
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> pcFiles = TEFileSystem::GetFiles(assetDir, ".tecontroller", true);
            for (const auto &filePath : pcFiles)
            {
                TEString filename = filePath.GetFilename();
                bool isSelected = (currentPC == filePath || currentPC == filename);
                if (TimeGUI::Selectable(filename.c_str(), isSelected))
                {
                    gmAsset->SetControllerAssetPath(filePath);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("##BrowseController", "Assets/Core/FolderIcon", TEVector2(browseW, 22.0f)))
    {
        EditorUtils::FileBrowserConfig cfg;
        cfg.Title = "Select Player Controller (.tecontroller)";
        cfg.ActionButtonText = "Select";
        cfg.InitialDirectory = Project::GetAssetDirectory();
        cfg.FilterExtension = ".tecontroller";
        cfg.AllowFilenameInput = false;
        TEString assetPath = tab.AssetPath;
        EditorUtils::OpenFileBrowser(cfg, [gmAsset, assetPath](const TEString &selectedPath) {
            gmAsset->SetControllerAssetPath(selectedPath);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        });
    }

    // ── Match Defaults ───────────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Match Defaults");

    TimeGUI::Text("Auto Spawn");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    bool autoSpawn = gmAsset->GetAutoSpawnPlayer();
    if (TimeGUI::Checkbox("##AutoSpawnPlayer", &autoSpawn))
    {
        gmAsset->SetAutoSpawnPlayer(autoSpawn);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Text("Time Scale");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(Max(80.0f, TimeGUI::GetContentRegionAvail().x - 10.0f));
    float timeScale = gmAsset->GetDefaultTimeScale();
    if (TimeGUI::DragFloat("##DefaultTimeScale", &timeScale, 0.05f, 0.0f, 5.0f, "%.2f"))
    {
        gmAsset->SetDefaultTimeScale(timeScale);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    // ── Variables (Local Registry) ───────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Variables (Local Registry)");

    const char *varTypes[] = {"Float", "Int", "Bool", "String"};
    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::InputText("##NewGMVarName", m_NewVarName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(74.0f);
    if (TimeGUI::BeginCombo("##NewGMVarType", varTypes[m_NewVarTypeIdx]))
    {
        for (int t = 0; t < 4; ++t)
        {
            if (TimeGUI::Selectable(varTypes[t], m_NewVarTypeIdx == t))
                m_NewVarTypeIdx = t;
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::InvisibleButton("##AddGMVar", TEVector2(22.0f, 22.0f)))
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
                GameManagerVar nv;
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
        if (TimeGUI::InvisibleButton("##DelGMVar", TEVector2(20.0f, 20.0f)))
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
}

void GameManagerAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    (void)graph;
    if (outScript.IsEmpty())
        outScript = CreateDefaultTemplate("GameRuleManager");
}

bool GameManagerAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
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
