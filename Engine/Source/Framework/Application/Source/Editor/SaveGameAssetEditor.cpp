#include "PreRequisites.h"
#include "SaveGameAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "SaveGame.hpp"
#include "SaveGameManager.hpp"
#include "TScriptAutoComplete.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(SaveGameAssetEditor)

SaveGameAssetEditor::SaveGameAssetEditor() : m_CodeEdit("##SaveGameCodeEdit")
{
    m_CodeEdit.SetLanguage(ECodeLanguage::TScript);
    m_CodeEdit.SetShowDiagnosticsPanel(true);
    m_CodeEdit.OnValidateRequested = [this](const TEString &src)
    {
        m_CodeEdit.SetDiagnostics(TScriptAutoComplete::ValidateTScript(src));
    };
}

void SaveGameAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/SaveGameIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Indigo / Purple
    dl.AddRectFilled(min, max, TIMEGUI_COL32(95, 80, 200, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(24, 20, 48, 255), 2.0f);

    // Floppy Disk / Save Icon
    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    dl.AddRectFilled(TEVector2(cx - 8.0f, cy - 8.0f), TEVector2(cx + 8.0f, cy + 8.0f), TIMEGUI_COL32(140, 120, 240, 255), 2.0f);
    dl.AddRectFilled(TEVector2(cx - 5.0f, cy - 8.0f), TEVector2(cx + 3.0f, cy - 3.0f), TIMEGUI_COL32(220, 220, 250, 255), 1.0f);
    dl.AddRectFilled(TEVector2(cx - 6.0f, cy + 1.0f), TEVector2(cx + 6.0f, cy + 7.0f), TIMEGUI_COL32(220, 220, 250, 255), 1.0f);
    */
}

void SaveGameAssetEditor::DrawEditor(EditorTab &tab)
{
    auto saveAsset = DynamicCastRef<SaveGame>(tab.LoadedAsset);
    if (!saveAsset)
    {
        saveAsset = CreateRef<SaveGame>();
        saveAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = saveAsset;
    }
    if (!saveAsset)
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.3f, 0.3f, 1.0f), "Failed to load SaveGame asset.");
        return;
    }

    if (m_LastLoadedPath != tab.AssetPath)
    {
        m_CodeEdit.SetText(saveAsset->GetSourceText());
        m_CodeEdit.SetDiagnostics(TScriptAutoComplete::ValidateTScript(saveAsset->GetSourceText()));
        m_LastLoadedPath = tab.AssetPath;

        m_CodeEdit.OnTextChanged = [&tab, saveAsset](const TEString &newText)
        {
            saveAsset->SetSourceText(newText);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        };
    }

    // Top Header & Save Button
    TimeGUI::TextColored(TEColor(0.85f, 0.88f, 0.92f, 1.0f), "SaveGame: %s", saveAsset->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.c_str());

    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 110.0f);
    if (TimeGUI::Button("Save Asset", TEVector2(95.0f, 24.0f)))
    {
        saveAsset->SetSourceText(m_CodeEdit.GetText());
        saveAsset->SaveToFile(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TimeGUI::Separator();

    // 2-Column Split: Left = Variables & Metadata, Right = TScript & World State
    TimeGUI::Columns(2, "SaveGameSplitColumns", true);

    // Left Column: Variables & Metadata
    TimeGUI::BeginChild("SaveGameLeftPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Header & Slot Metadata");

    TEString slotBuf = saveAsset->SlotName;
    if (TimeGUI::InputText("Slot Name", slotBuf))
    {
        saveAsset->SlotName = slotBuf;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    int versionVal = static_cast<int>(saveAsset->Version);
    if (TimeGUI::InputInt("Version", &versionVal))
    {
        saveAsset->Version = static_cast<uint32_t>(Max(1, versionVal));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    float playtimeVal = saveAsset->PlaytimeSeconds;
    if (TimeGUI::DragFloat("Playtime (s)", &playtimeVal, 1.0f, 0.0f, 10000000.0f, "%.1f s"))
    {
        saveAsset->PlaytimeSeconds = playtimeVal;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::TextDisabled("Timestamp: %llu", saveAsset->Timestamp);

    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Persistent Variables Inspector");

    // Add New Variable Section
    static TEString s_NewKey = "";
    static int s_SelectedTypeIdx = 0;
    const char *typeNames[] = {"Int64", "Double", "String", "Bool"};

    TimeGUI::SetNextItemWidth(130.0f);
    TimeGUI::InputText("##NewVarKey", s_NewKey);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(90.0f);
    TimeGUI::Combo("##NewVarType", &s_SelectedTypeIdx, typeNames, 4);
    TimeGUI::SameLine();
    if (TimeGUI::Button("Add Variable"))
    {
        if (!s_NewKey.empty())
        {
            if (s_SelectedTypeIdx == 0) saveAsset->SetInt(s_NewKey, 0);
            else if (s_SelectedTypeIdx == 1) saveAsset->SetFloat(s_NewKey, 0.0);
            else if (s_SelectedTypeIdx == 2) saveAsset->SetString(s_NewKey, "");
            else if (s_SelectedTypeIdx == 3) saveAsset->SetBool(s_NewKey, false);

            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            s_NewKey = "";
        }
    }

    TimeGUI::Spacing();

    // Variable Tables
    TEString keyToRemove = "";
    int typeToRemove = -1;

    // Ints
    for (auto &pair : saveAsset->GetAllInts())
    {
        int val = static_cast<int>(pair.second);
        TimeGUI::PushID(pair.first.c_str());
        TimeGUI::TextColored(TEColor(0.4f, 0.8f, 1.0f, 1.0f), "[Int]");
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(140.0f);
        if (TimeGUI::InputInt(pair.first.c_str(), &val))
        {
            pair.second = val;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
        {
            keyToRemove = pair.first;
            typeToRemove = 0;
        }
        TimeGUI::PopID();
    }

    // Floats
    for (auto &pair : saveAsset->GetAllFloats())
    {
        float val = static_cast<float>(pair.second);
        TimeGUI::PushID(pair.first.c_str());
        TimeGUI::TextColored(TEColor(0.4f, 1.0f, 0.6f, 1.0f), "[Float]");
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(140.0f);
        if (TimeGUI::DragFloat(pair.first.c_str(), &val, 0.1f))
        {
            pair.second = val;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
        {
            keyToRemove = pair.first;
            typeToRemove = 1;
        }
        TimeGUI::PopID();
    }

    // Strings
    for (auto &pair : saveAsset->GetAllStrings())
    {
        TEString val = pair.second;
        TimeGUI::PushID(pair.first.c_str());
        TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.4f, 1.0f), "[Str]");
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(140.0f);
        if (TimeGUI::InputText(pair.first.c_str(), val))
        {
            pair.second = val;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
        {
            keyToRemove = pair.first;
            typeToRemove = 2;
        }
        TimeGUI::PopID();
    }

    // Bools
    for (auto &pair : saveAsset->GetAllBools())
    {
        bool val = pair.second;
        TimeGUI::PushID(pair.first.c_str());
        TimeGUI::TextColored(TEColor(1.0f, 0.4f, 0.6f, 1.0f), "[Bool]");
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox(pair.first.c_str(), &val))
        {
            pair.second = val;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
        {
            keyToRemove = pair.first;
            typeToRemove = 3;
        }
        TimeGUI::PopID();
    }

    if (!keyToRemove.empty())
    {
        if (typeToRemove == 0) saveAsset->RemoveInt(keyToRemove);
        else if (typeToRemove == 1) saveAsset->RemoveFloat(keyToRemove);
        else if (typeToRemove == 2) saveAsset->RemoveString(keyToRemove);
        else if (typeToRemove == 3) saveAsset->RemoveBool(keyToRemove);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    // Right Column: TScript Serialization Hooks & World State JSON
    TimeGUI::BeginChild("SaveGameRightPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "Save & Load TScript Hooks");
    m_CodeEdit.DrawSelf();

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "Serialized World State Snapshot (JSON)");

    TEString worldStateBuf = saveAsset->GetSerializedWorldState();
    if (TimeGUI::InputTextMultiline("##WorldStateJSON", worldStateBuf, TEVector2(-1.0f, 180.0f)))
    {
        saveAsset->SetSerializedWorldState(worldStateBuf);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::EndChild();

    TimeGUI::Columns(1);
}
