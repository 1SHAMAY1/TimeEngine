#include "PreRequisites.h"
#include "UserStructAssetEditor.hpp"
#include "UserStructAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

void UserStructAssetEditor::DrawEditor(EditorTab &tab)
{
    auto structAsset = DynamicCastRef<UserStructAsset>(tab.LoadedAsset);
    if (!structAsset)
    {
        structAsset = CreateRef<UserStructAsset>();
        structAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = structAsset;
    }
    if (!structAsset)
        return;

    TimeGUI::TextColored(TEColor(0.30f, 0.65f, 0.98f, 1.0f), "User Struct: %s", structAsset->GetName().c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Struct", "UI/SaveIcon"))
    {
        if (structAsset->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TimeGUI::Separator();

    static TEString s_NewFieldName = "";
    static TEString s_NewFieldType = "Float";
    static TEContainerKind s_NewFieldContainer = TEContainerKind::Single;
    static TEString s_NewFieldKeyType = "String";

    TimeGUI::Text("Add Field:");
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::InputTextWithHint("##NewStructField", "Field Name...", s_NewFieldName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(160.0f);
    EditorUtils::DrawTypePicker("UserStructNewField", s_NewFieldType, &s_NewFieldContainer, TETypeFilter_All,
                                &s_NewFieldKeyType);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add Field", "UI/AddIcon"))
    {
        if (!s_NewFieldName.IsEmpty())
        {
            UserStructField f;
            f.Name = s_NewFieldName;
            f.TypeName = s_NewFieldType;
            f.Container = s_NewFieldContainer;
            f.DefaultValue = DataPropertyValue::CreateDefaultForType(f.TypeName, f.Container, s_NewFieldKeyType);
            structAsset->AddField(f);
            structAsset->RegisterInReflection();
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            s_NewFieldName.Clear();
        }
    }

    TimeGUI::Separator();

    auto &fields = structAsset->GetFields();
    TimeGUI::Text("Fields (%zu):", fields.Num());

    int removeIdx = -1;
    bool modified = false;

    for (size_t i = 0; i < fields.Num(); ++i)
    {
        UserStructField &f = fields[i];
        TEString rowId = TEString::FromInt(static_cast<int>(i));
        TimeGUI::PushID(rowId.c_str());

        // Header row: Name | Type + Container (+ Map Key) | Delete
        TimeGUI::SetNextItemWidth(140.0f);
        if (TimeGUI::InputText("##name", f.Name))
            modified = true;

        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(150.0f);
        TEString keyType = f.DefaultValue.GetKeyTypeName();
        if (EditorUtils::DrawTypePicker("StructFieldType_" + rowId, f.TypeName, &f.Container, TETypeFilter_All,
                                        &keyType))
        {
            f.DefaultValue = DataPropertyValue::CreateDefaultForType(f.TypeName, f.Container, keyType);
            modified = true;
        }

        TimeGUI::SameLine();
        if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
        {
            removeIdx = static_cast<int>(i);
            modified = true;
        }

        // Default value row via unified PropertyValueEditor (keeps Delete aligned on header row even when expanded)
        TimeGUI::Indent(16.0f);
        if (EditorUtils::DrawPropertyValueEditor("Default##def_" + rowId, f.DefaultValue, &modified))
            modified = true;
        TimeGUI::Unindent(16.0f);

        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
        structAsset->RemoveField(static_cast<size_t>(removeIdx));

    if (modified)
    {
        structAsset->RegisterInReflection();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void UserStructAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/UserStructIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(UserStructAssetEditor);
