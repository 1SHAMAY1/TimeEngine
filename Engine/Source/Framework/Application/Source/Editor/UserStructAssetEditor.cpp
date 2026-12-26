#include "PreRequisites.h"
#include "UserStructAssetEditor.hpp"
#include "UserStructAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

void UserStructAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    UserStructAsset *structAsset = world.GetData<UserStructAsset>(tab.LoadedAssetHandle);
    if (!structAsset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "UserStruct");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "UserStruct", tab.AssetPath.GetStem(),
                                           tab.AssetPath);
        structAsset = world.GetData<UserStructAsset>(tab.LoadedAssetHandle);
    }
    if (!structAsset)
        return;

    TimeGUI::TextColored(TEColor(0.30f, 0.65f, 0.98f, 1.0f), "User Struct: %s", structAsset->Name.c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Struct", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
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

    auto &fields = structAsset->Fields;
    TimeGUI::Text("Fields (%zu):", fields.Num());

    int32 removeIdx = -1;
    bool modified = false;

    for (size_t i = 0; i < fields.Num(); ++i)
    {
        UserStructField &f = fields[i];
        TEString rowId = TEString::FromInt(TECast<int32>(i));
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
            removeIdx = TECast<int32>(i);
            modified = true;
        }

        // Default value row via unified PropertyValueEditor (keeps Delete aligned on header row even when expanded)
        TimeGUI::Indent(16.0f);
        if (EditorUtils::DrawPropertyValueEditor("Default##def_" + rowId, f.DefaultValue, &modified))
            modified = true;
        if (TimeGUI::TreeNodeEx(("Metadata##meta_" + rowId).c_str()))
        {
            TEArray<TEString> boolCandidates;
            for (size_t c = 0; c < fields.Num(); ++c)
            {
                if (c != i && fields[c].TypeName.Equals("Bool", ESearchCase::IgnoreCase))
                    boolCandidates.Add(fields[c].Name);
            }
            TEPropertySpec tempSpec = f.RareSpec ? *f.RareSpec : TEPropertySpec{};
            if (EditorUtils::DrawPropertySpecEditor("StructSpec_" + rowId, tempSpec, TEMemberModifiers::Public(),
                                                    &boolCandidates))
            {
                if (tempSpec.IsDefault())
                    f.RareSpec.Reset();
                else
                    f.EnsureSpec() = tempSpec;
                modified = true;
            }
            TimeGUI::TreePop();
        }
        TimeGUI::Unindent(16.0f);

        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
        structAsset->RemoveField(TECast<size_t>(removeIdx));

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
