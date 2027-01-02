#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "TimeGUI.hpp"
#include "UserStructAsset.hpp"
#include "Utils/TEFileSystem.hpp"

static void DrawUserStructEditor(AssetEditorTabComponent &tab)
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

    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextColored(TEColor(0.30f, 0.65f, 0.98f, 1.0f), "User Struct: " + structAsset->Name);
    if (EditorUtils::SuccessIconButton("Save Struct", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    static TEString s_NewFieldName = "";
    static TEString s_NewFieldType = "Float";
    static TEContainerKind s_NewFieldContainer = TEContainerKind::Single;
    static TEString s_NewFieldKeyType = "String";

    TimeGUI::Text("Add Field:");
    TimeGUI::BeginRow(6.0f);
    TimeGUI::InputText("##NewStructField", s_NewFieldName, "Field Name...");
    EditorUtils::DrawTypePicker("UserStructNewField", s_NewFieldType, &s_NewFieldContainer, TETypeFilter_All,
                                &s_NewFieldKeyType);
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
    TimeGUI::EndRow();

    TimeGUI::Separator();

    auto &fields = structAsset->Fields;
    TimeGUI::Text("Fields (" + TEString::FromUInt64(TECast<uint64>(fields.Num())) + "):");

    int32 removeIdx = -1;
    bool modified = false;

    for (size_t i = 0; i < fields.Num(); ++i)
    {
        UserStructField &f = fields[i];
        TEString rowId = TEString::FromInt(TECast<int32>(i));
        TimeGUI::PushID(rowId);

        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::InputText("##name", f.Name))
            modified = true;

        TEString keyType = f.DefaultValue.GetKeyTypeName();
        if (EditorUtils::DrawTypePicker("StructFieldType_" + rowId, f.TypeName, &f.Container, TETypeFilter_All,
                                        &keyType))
        {
            f.DefaultValue = DataPropertyValue::CreateDefaultForType(f.TypeName, f.Container, keyType);
            modified = true;
        }

        if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
        {
            removeIdx = TECast<int32>(i);
            modified = true;
        }
        TimeGUI::EndRow();

        if (EditorUtils::DrawPropertyValueEditor("Default##def_" + rowId, f.DefaultValue, &modified))
            modified = true;
        if (TimeGUI::TreeNode("Metadata##meta_" + rowId))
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

static AssetEditorDescriptorComponent BuildUserStructEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "UserStruct";
    desc.Category = "Data";
    desc.Description = "User-defined reflected struct asset";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "UserStruct: " + name + "\nFieldCount: 0\n"; };
    desc.DrawEditorFn = &DrawUserStructEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab) -> bool
    {
        if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
            return false;
        if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/UserStructIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(UserStruct, BuildUserStructEditorDesc)
