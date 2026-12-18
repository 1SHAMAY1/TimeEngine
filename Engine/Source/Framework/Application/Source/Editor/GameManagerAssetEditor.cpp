#include "PreRequisites.h"
#include "GameManagerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "TScriptParser.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(GameManagerAssetEditor)

GameManagerAssetEditor::GameManagerAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
}

void GameManagerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/GameManagerIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Warm Amber / Gold
    dl.AddRectFilled(min, max, TIMEGUI_COL32(225, 160, 30, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(32, 28, 22, 255), 2.0f);

    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    // Base bar of crown
    dl.AddRectFilled(TEVector2(cx - 10.0f, cy + 2.0f), TEVector2(cx + 10.0f, cy + 6.0f), TIMEGUI_COL32(245, 195, 45, 255),
                     1.0f);

    // Crown peaks
    dl.AddTriangleFilled(TEVector2(cx - 10.0f, cy + 2.0f), TEVector2(cx - 9.0f, cy - 6.0f),
                         TEVector2(cx - 3.0f, cy + 2.0f), TIMEGUI_COL32(245, 195, 45, 255));
    dl.AddTriangleFilled(TEVector2(cx - 4.5f, cy + 2.0f), TEVector2(cx, cy - 9.0f), TEVector2(cx + 4.5f, cy + 2.0f),
                         TIMEGUI_COL32(255, 225, 90, 255));
    dl.AddTriangleFilled(TEVector2(cx + 3.0f, cy + 2.0f), TEVector2(cx + 9.0f, cy - 6.0f),
                         TEVector2(cx + 10.0f, cy + 2.0f), TIMEGUI_COL32(245, 195, 45, 255));
    */
}

TEString GameManagerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString className = name.IsEmpty() ? "GameRuleManager" : name;
    return "---BeginTScript---\n"
           "class " + className + " : TComponent\n\n"
           "    on_ready() {\n"
           "        TE_CORE_INFO(\"Game Manager initialized.\");\n"
           "    }\n"
           "---EndTScript---\n\n"
           "PlayerAssetPath: \n"
           "ControllerAssetPath: \n";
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
    return true;
}

bool GameManagerAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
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

    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Gameplay Bindings");

    TEString currentPlayer = gmAsset->GetPlayerAssetPath();
    TEString playerPreview = currentPlayer.IsEmpty() ? "[None]" : currentPlayer.GetFilename();

    if (TimeGUI::BeginCombo("Player Asset (.teplayer)", playerPreview.c_str()))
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

    // Player Controller Asset Dropdown Picker
    TEString currentPC = gmAsset->GetControllerAssetPath();
    TEString pcPreview = currentPC.IsEmpty() ? "[None]" : currentPC.GetFilename();

    if (TimeGUI::BeginCombo("Controller (.tecontroller)", pcPreview.c_str()))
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
}

void GameManagerAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "class GameRuleManager : TComponent\n\n"
                    "    on_ready() {\n"
                    "        TE_CORE_INFO(\"Game Manager initialized.\");\n"
                    "    }\n";
    }
}

bool GameManagerAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(inScript, &diag))
    {
        outError = diag.message;
        return false;
    }

    if (outGraph.GetNodes().IsEmpty())
    {
        auto initNode = CreateRef<GraphNode>();
        initNode->ID = 1;
        initNode->Title = "OnGameStart";
        initNode->NodeType = "GameEventNode";
        initNode->Position = TEVector2(80.0f, 120.0f);

        GraphPinType flowPinType(GraphPinKind::Flow, "Exec", TEColor(0.2f, 0.8f, 1.0f, 1.0f));
        initNode->OutputPins.Add(GraphPin(101, 1, "Exec", flowPinType, PinDirection::Output));

        auto spawnNode = CreateRef<GraphNode>();
        spawnNode->ID = 2;
        spawnNode->Title = "SpawnDefaultPlayer";
        spawnNode->NodeType = "SpawnNode";
        spawnNode->Position = TEVector2(360.0f, 120.0f);
        spawnNode->InputPins.Add(GraphPin(201, 2, "Exec", flowPinType, PinDirection::Input));

        outGraph.GetNodes().Add(initNode);
        outGraph.GetNodes().Add(spawnNode);
        outGraph.GetConnections().Add(GraphConnection(1, 1, 101, 2, 201));
    }
    return true;
}
