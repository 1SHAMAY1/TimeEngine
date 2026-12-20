#include "PreRequisites.h"
#include "UserEnumAssetEditor.hpp"
#include "UserEnumAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

void UserEnumAssetEditor::DrawEditor(EditorTab &tab)
{
    auto enumAsset = DynamicCastRef<UserEnumAsset>(tab.LoadedAsset);
    if (!enumAsset)
    {
        enumAsset = CreateRef<UserEnumAsset>();
        enumAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = enumAsset;
    }
    if (!enumAsset)
        return;

    TimeGUI::TextColored(TEColor(0.95f, 0.75f, 0.25f, 1.0f), "User Enum: %s", enumAsset->GetName().c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Enum", "UI/SaveIcon"))
    {
        if (enumAsset->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TimeGUI::Separator();

    static TEString s_NewEntryName = "";
    static int s_NewEntryValue = 0;

    TimeGUI::Text("Add Entry:");
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::InputTextWithHint("##NewEnumEntry", "Enumerator Name...", s_NewEntryName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(90.0f);
    TimeGUI::DragInt("##NewEnumVal", &s_NewEntryValue);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add Entry", "UI/AddIcon"))
    {
        if (!s_NewEntryName.IsEmpty())
        {
            enumAsset->AddEntry(s_NewEntryName, static_cast<int64_t>(s_NewEntryValue), s_NewEntryName);
            enumAsset->RegisterInReflection();
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            s_NewEntryName.Clear();
            ++s_NewEntryValue;
        }
    }

    TimeGUI::Separator();

    auto &entries = enumAsset->GetEntries();
    TimeGUI::Text("Entries (%zu):", entries.Num());

    int removeIdx = -1;
    bool modified = false;

    for (size_t i = 0; i < entries.Num(); ++i)
    {
        TEEnumEntry &e = entries[i];
        TEString rowId = TEString::FromInt(static_cast<int>(i));
        TimeGUI::PushID(rowId.c_str());

        TimeGUI::SetNextItemWidth(150.0f);
        if (TimeGUI::InputText("##name", e.Name))
            modified = true;

        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(150.0f);
        if (TimeGUI::InputText("##display", e.DisplayName))
            modified = true;

        TimeGUI::SameLine();
        int valInt = static_cast<int>(e.Value);
        TimeGUI::SetNextItemWidth(80.0f);
        if (TimeGUI::DragInt("##val", &valInt))
        {
            e.Value = static_cast<int64_t>(valInt);
            modified = true;
        }

        TimeGUI::SameLine();
        if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
        {
            removeIdx = static_cast<int>(i);
            modified = true;
        }

        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
        enumAsset->RemoveEntry(static_cast<size_t>(removeIdx));

    if (modified)
    {
        enumAsset->RegisterInReflection();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void UserEnumAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/DataAssetIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(UserEnumAssetEditor);
