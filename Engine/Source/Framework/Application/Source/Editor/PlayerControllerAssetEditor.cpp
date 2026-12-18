#include "PreRequisites.h"
#include "PlayerControllerAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "TScriptParser.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(PlayerControllerAssetEditor)

PlayerControllerAssetEditor::PlayerControllerAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
}

void PlayerControllerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerControllerIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Vibrant Purple
    dl.AddRectFilled(min, max, TIMEGUI_COL32(165, 80, 220, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(28, 20, 36, 255), 2.0f);

    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    // Gamepad body
    dl.AddRectFilled(TEVector2(cx - 13.0f, cy - 7.5f), TEVector2(cx + 13.0f, cy + 7.5f), TIMEGUI_COL32(200, 130, 255, 255),
                     3.5f);

    // Left D-Pad cross
    float dx = cx - 6.5f;
    float ds = 3.5f;
    dl.AddRectFilled(TEVector2(dx - 1.2f, cy - ds), TEVector2(dx + 1.2f, cy + ds), TIMEGUI_COL32(28, 20, 36, 255), 0.5f);
    dl.AddRectFilled(TEVector2(dx - ds, cy - 1.2f), TEVector2(dx + ds, cy + 1.2f), TIMEGUI_COL32(28, 20, 36, 255), 0.5f);

    // Right Action Buttons (4 dots)
    float bx = cx + 6.5f;
    float br = 1.2f;
    dl.AddCircleFilled(TEVector2(bx, cy - 2.8f), br, TIMEGUI_COL32(255, 120, 120, 255));
    dl.AddCircleFilled(TEVector2(bx, cy + 2.8f), br, TIMEGUI_COL32(120, 255, 120, 255));
    dl.AddCircleFilled(TEVector2(bx - 2.8f, cy), br, TIMEGUI_COL32(120, 180, 255, 255));
    dl.AddCircleFilled(TEVector2(bx + 2.8f, cy), br, TIMEGUI_COL32(255, 220, 100, 255));
    */
}

TEString PlayerControllerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString className = name.IsEmpty() ? "GamePlayerController" : name;
    return "---BeginTScript---\n"
           "class " + className + " : TComponent\n\n"
           "    on_ready() {\n"
           "    }\n\n"
           "    on_action(string actionName) {\n"
           "        if (actionName == \"Jump\") {\n"
           "        }\n"
           "    }\n"
           "---EndTScript---\n\n"
           "MappingContextPath: \n"
           "EnableLookAtCursor: false\n"
           "Deadzone: 0.15\n";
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
    return true;
}

bool PlayerControllerAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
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

    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Input Mapping Context & Controls");

    TEString currentImc = pcAsset->GetMappingContextPath();
    TEString imcPreview = currentImc.IsEmpty() ? "[None]" : currentImc.GetFilename();

    if (TimeGUI::BeginCombo("Input Mapping (.teimc)", imcPreview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", currentImc.IsEmpty()))
        {
            pcAsset->SetMappingContextPath("");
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
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
        }
        TimeGUI::EndCombo();
    }

    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "Controller Settings");
    bool lookAtCursor = pcAsset->GetEnableLookAtCursor();
    if (TimeGUI::Checkbox("Look At Cursor", &lookAtCursor))
    {
        pcAsset->SetEnableLookAtCursor(lookAtCursor);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    float deadzone = pcAsset->GetDeadzone();
    if (TimeGUI::DragFloat("Deadzone", &deadzone, 0.01f, 0.0f, 1.0f))
    {
        pcAsset->SetDeadzone(deadzone);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void PlayerControllerAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "class GamePlayerController : TComponent\n"
                    "\n"
                    "    on_ready() {\n"
                    "    }\n"
                    "\n"
                    "    on_action(string actionName) {\n"
                    "        if (actionName == \"Jump\") {\n"
                    "        }\n"
                    "    }\n";
    }
}

bool PlayerControllerAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(inScript, &diag))
    {
        outError = diag.message;
        return false;
    }

    if (outGraph.GetNodes().IsEmpty())
    {
        auto inputNode = CreateRef<GraphNode>();
        inputNode->ID = 1;
        inputNode->Title = "InputAction";
        inputNode->NodeType = "InputActionNode";
        inputNode->Position = TEVector2(80.0f, 120.0f);

        GraphPinType flowPinType(GraphPinKind::Flow, "Exec", TEColor(0.2f, 0.8f, 1.0f, 1.0f));
        inputNode->OutputPins.Add(GraphPin(101, 1, "Triggered", flowPinType, PinDirection::Output));

        auto routeNode = CreateRef<GraphNode>();
        routeNode->ID = 2;
        routeNode->Title = "RouteToPlayer";
        routeNode->NodeType = "RouteNode";
        routeNode->Position = TEVector2(360.0f, 120.0f);
        routeNode->InputPins.Add(GraphPin(201, 2, "Exec", flowPinType, PinDirection::Input));

        outGraph.GetNodes().Add(inputNode);
        outGraph.GetNodes().Add(routeNode);
        outGraph.GetConnections().Add(GraphConnection(1, 1, 101, 2, 201));
    }
    return true;
}
