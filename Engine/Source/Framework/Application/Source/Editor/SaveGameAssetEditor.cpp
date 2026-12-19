#include "PreRequisites.h"
#include "SaveGameAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "SaveGameManager.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(SaveGameAssetEditor)

SaveGameAssetEditor::SaveGameAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
}

void SaveGameAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/SaveGameIcon", min, max);
}

TEString SaveGameAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString className = name.IsEmpty() ? "GameSaveData" : name;
    return "// TimeEngine SaveGame Script\n"
           "class " + className + " : SaveGame\n\n"
           "    on_save() {\n"
           "        SaveGame.CaptureWorldState()\n"
           "        TE_CORE_INFO(\"Saved game state.\")\n"
           "    }\n\n"
           "    on_load() {\n"
           "        SaveGame.RestoreWorldState()\n"
           "        TE_CORE_INFO(\"Loaded game state.\")\n"
           "    }\n";
}

bool SaveGameAssetEditor::OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph)
{
    auto saveAsset = DynamicCastRef<SaveGame>(tab.LoadedAsset);
    if (!saveAsset)
    {
        saveAsset = CreateRef<SaveGame>();
        if (TEFileSystem::Exists(tab.AssetPath))
            saveAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = saveAsset;
    }

    outScript = saveAsset->GetSourceText();
    if (outScript.IsEmpty())
        OnGraphToScript(outGraph, outScript);

    m_StatusMsg = "";
    return true;
}

bool SaveGameAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
    (void)inGraph;
    auto saveAsset = DynamicCastRef<SaveGame>(tab.LoadedAsset);
    if (!saveAsset)
    {
        saveAsset = CreateRef<SaveGame>();
        if (TEFileSystem::Exists(tab.AssetPath))
            saveAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = saveAsset;
    }

    saveAsset->SetSourceText(inScript);
    return saveAsset->SaveToFile(tab.AssetPath);
}

void SaveGameAssetEditor::OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript)
{
    if (auto saveAsset = DynamicCastRef<SaveGame>(tab.LoadedAsset))
        saveAsset->SetSourceText(inScript);
}

void SaveGameAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    auto saveAsset = DynamicCastRef<SaveGame>(tab.LoadedAsset);
    if (!saveAsset)
    {
        saveAsset = CreateRef<SaveGame>();
        saveAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = saveAsset;
    }
    if (!saveAsset)
        return;

    const float fieldStartX = 112.0f;
    const float fieldW = Max(80.0f, TimeGUI::GetContentRegionAvail().x - fieldStartX - 10.0f);

    // ── Slot Metadata ────────────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Slot Metadata");

    TimeGUI::Text("Slot Name");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::InputText("##SlotName", saveAsset->SlotName))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    TimeGUI::Text("Version");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldW);
    int versionVal = static_cast<int>(saveAsset->Version);
    if (TimeGUI::DragInt("##SaveVersion", &versionVal, 1.0f, 1, 9999))
    {
        saveAsset->Version = static_cast<uint32_t>(Max(1, versionVal));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Text("Playtime (s)");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat("##Playtime", &saveAsset->PlaytimeSeconds, 1.0f, 0.0f, 10000000.0f, "%.1f s"))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    TimeGUI::Text("Timestamp");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::TextDisabled("%llu", saveAsset->Timestamp);

    // Quick Slot Test
    TimeGUI::Spacing();
    float availW = TimeGUI::GetContentRegionAvail().x;
    bool twoCol = availW >= 210.0f;
    float testBtnW = twoCol ? Max(80.0f, (availW - 8.0f) * 0.5f) : availW;
    if (EditorUtils::SuccessIconButton("Save Slot##TestSaveSlot", "UI/SaveIcon", TEVector2(testBtnW, 24.0f)))
    {
        bool ok = SaveGameManager::SaveGameToSlot(saveAsset, saveAsset->SlotName);
        m_StatusMsg = ok ? ("Saved slot '" + saveAsset->SlotName + "'") : "Failed to save slot";
    }
    if (twoCol)
        TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Load Slot##TestLoadSlot", "UI/ImportIcon", TEVector2(testBtnW, 24.0f)))
    {
        auto loaded = SaveGameManager::LoadGameFromSlot(saveAsset->SlotName);
        if (loaded)
        {
            tab.LoadedAsset = loaded;
            saveAsset = loaded;
            m_StatusMsg = "Loaded slot '" + saveAsset->SlotName + "'";
        }
        else
        {
            m_StatusMsg = "Slot '" + saveAsset->SlotName + "' not found";
        }
    }
    if (!m_StatusMsg.IsEmpty())
        TimeGUI::TextDisabled("%s", m_StatusMsg.c_str());

    // ── Persistent Variables ─────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Persistent Variables");

    const char *typeNames[] = {"Int", "Float", "String", "Bool"};
    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::InputText("##NewSaveKey", m_NewVarKey);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(74.0f);
    if (TimeGUI::BeginCombo("##NewSaveType", typeNames[m_SelectedTypeIdx]))
    {
        for (int t = 0; t < 4; ++t)
        {
            if (TimeGUI::Selectable(typeNames[t], m_SelectedTypeIdx == t))
                m_SelectedTypeIdx = t;
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::InvisibleButton("##AddSaveVar", TEVector2(22.0f, 22.0f)))
    {
        if (!m_NewVarKey.IsEmpty())
        {
            if (m_SelectedTypeIdx == 0)
                saveAsset->SetInt(m_NewVarKey, 0);
            else if (m_SelectedTypeIdx == 1)
                saveAsset->SetFloat(m_NewVarKey, 0.0);
            else if (m_SelectedTypeIdx == 2)
                saveAsset->SetString(m_NewVarKey, "");
            else if (m_SelectedTypeIdx == 3)
                saveAsset->SetBool(m_NewVarKey, false);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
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
        TimeGUI::SetTooltip("Add persistent variable");

    TEString keyToRemove;
    int typeToRemove = -1;
    const float iconColX = TimeGUI::GetWindowWidth() - 30.0f;
    const float inputW = Max(60.0f, iconColX - fieldStartX - 8.0f);

    auto drawRemoveIcon = [&](const char *id) -> bool {
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(iconColX);
        bool clicked = TimeGUI::InvisibleButton(id, TEVector2(20.0f, 20.0f));
        TEVector2 bMin = TimeGUI::GetItemRectMin();
        TEVector2 bMax = TimeGUI::GetItemRectMax();
        TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        unsigned int col = TimeGUI::IsItemHovered() ? 0xFF6666FF : 0xFF4444CC;
        UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                    TEVector2(center.x + 6.0f, center.y + 6.0f), col);
        return clicked;
    };

    for (auto &pair : saveAsset->GetAllInts())
    {
        TimeGUI::PushID(("i_" + pair.first).c_str());
        int val = static_cast<int>(pair.second);
        TimeGUI::Text("%s", pair.first.c_str());
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldStartX);
        TimeGUI::SetNextItemWidth(inputW);
        if (TimeGUI::DragInt("##Val", &val, 1.0f, -1000000, 1000000))
        {
            pair.second = static_cast<int64_t>(val);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        if (drawRemoveIcon("##Del"))
        {
            keyToRemove = pair.first;
            typeToRemove = 0;
        }
        TimeGUI::PopID();
    }

    for (auto &pair : saveAsset->GetAllFloats())
    {
        TimeGUI::PushID(("f_" + pair.first).c_str());
        float val = static_cast<float>(pair.second);
        TimeGUI::Text("%s", pair.first.c_str());
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldStartX);
        TimeGUI::SetNextItemWidth(inputW);
        if (TimeGUI::DragFloat("##Val", &val, 0.1f, -1000000.0f, 1000000.0f, "%.2f"))
        {
            pair.second = static_cast<double>(val);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        if (drawRemoveIcon("##Del"))
        {
            keyToRemove = pair.first;
            typeToRemove = 1;
        }
        TimeGUI::PopID();
    }

    for (auto &pair : saveAsset->GetAllStrings())
    {
        TimeGUI::PushID(("s_" + pair.first).c_str());
        TimeGUI::Text("%s", pair.first.c_str());
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldStartX);
        TimeGUI::SetNextItemWidth(inputW);
        if (TimeGUI::InputText("##Val", pair.second))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        if (drawRemoveIcon("##Del"))
        {
            keyToRemove = pair.first;
            typeToRemove = 2;
        }
        TimeGUI::PopID();
    }

    for (auto &pair : saveAsset->GetAllBools())
    {
        TimeGUI::PushID(("b_" + pair.first).c_str());
        TimeGUI::Text("%s", pair.first.c_str());
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldStartX);
        if (TimeGUI::Checkbox("##Val", &pair.second))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        if (drawRemoveIcon("##Del"))
        {
            keyToRemove = pair.first;
            typeToRemove = 3;
        }
        TimeGUI::PopID();
    }

    if (typeToRemove == 0)
        saveAsset->RemoveInt(keyToRemove);
    else if (typeToRemove == 1)
        saveAsset->RemoveFloat(keyToRemove);
    else if (typeToRemove == 2)
        saveAsset->RemoveString(keyToRemove);
    else if (typeToRemove == 3)
        saveAsset->RemoveBool(keyToRemove);
    if (typeToRemove != -1)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

void SaveGameAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    (void)graph;
    if (outScript.IsEmpty())
        outScript = CreateDefaultTemplate("GameSaveData");
}

bool SaveGameAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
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
