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
    bool isBitmask = enumAsset->IsBitmask();
    if (TimeGUI::Checkbox("Bitmask Flags", &isBitmask))
    {
        enumAsset->SetIsBitmask(isBitmask);
        enumAsset->RegisterInReflection();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (isBitmask)
    {
        TimeGUI::SameLine();
        if (EditorUtils::PrimaryButton("Auto Power-of-2"))
        {
            auto &entries = enumAsset->GetEntries();
            int64_t bit = 1;
            for (size_t i = 0; i < entries.Num(); ++i)
            {
                if (entries[i].Name.Equals("None", ESearchCase::IgnoreCase))
                    entries[i].Value = 0;
                else
                {
                    entries[i].Value = bit;
                    bit <<= 1;
                }
            }
            enumAsset->RegisterInReflection();
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Enum", "UI/SaveIcon"))
    {
        if (enumAsset->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TimeGUI::Separator();

    static TEString s_NewEntryName = "";
    static int s_NewEntryValue = 0;
    if (isBitmask && s_NewEntryValue == 0)
        s_NewEntryValue = 1;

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
            if (isBitmask)
                s_NewEntryValue = (s_NewEntryValue <= 0) ? 1 : (s_NewEntryValue << 1);
            else
                ++s_NewEntryValue;
        }
    }

    TimeGUI::Separator();

    auto &entries = enumAsset->GetEntries();
    TimeGUI::Text("Entries (%zu):", entries.Num());

    int removeIdx = -1;
    bool modified = false;

    if (entries.IsEmpty())
    {
        TimeGUI::TextDisabled("No entries yet. Use Add Entry above.");
    }
    else if (TimeGUI::BeginTable("##EnumEntriesTable", 4,
                                 TimeGUITableFlags_Borders | TimeGUITableFlags_RowBg |
                                     TimeGUITableFlags_SizingStretchProp))
    {
        TimeGUI::TableSetupColumn("Name", TimeGUITableColumnFlags_WidthStretch, 0.35f);
        TimeGUI::TableSetupColumn("Display Name", TimeGUITableColumnFlags_WidthStretch, 0.35f);
        TimeGUI::TableSetupColumn("Value", TimeGUITableColumnFlags_WidthStretch, 0.18f);
        TimeGUI::TableSetupColumn("Actions", TimeGUITableColumnFlags_WidthFixed, 90.0f);
        TimeGUI::TableHeadersRow();

        for (size_t i = 0; i < entries.Num(); ++i)
        {
            TEEnumEntry &e = entries[i];
            TimeGUI::TableNextRow();
            TEString rowId = TEString::FromInt(static_cast<int>(i));
            TimeGUI::PushID(rowId.c_str());

            TimeGUI::TableNextColumn();
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##name", e.Name))
                modified = true;

            TimeGUI::TableNextColumn();
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##display", e.DisplayName))
                modified = true;

            TimeGUI::TableNextColumn();
            int valInt = static_cast<int>(e.Value);
            TimeGUI::SetNextItemWidth(isBitmask ? 64.0f : -1.0f);
            if (TimeGUI::DragInt("##val", &valInt))
            {
                e.Value = static_cast<int64_t>(valInt);
                modified = true;
            }
            if (isBitmask)
            {
                TimeGUI::SameLine();
                TimeGUI::TextDisabled("0x%llX", static_cast<unsigned long long>(e.Value));
            }

            TimeGUI::TableNextColumn();
            if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
            {
                removeIdx = static_cast<int>(i);
                modified = true;
            }

            TimeGUI::PopID();
        }
        TimeGUI::EndTable();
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
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/UserEnumIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(UserEnumAssetEditor);
