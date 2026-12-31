#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "TimeGUI.hpp"
#include "UserEnumAsset.hpp"
#include "Utils/TEFileSystem.hpp"

static void DrawUserEnumEditor(AssetEditorTabComponent &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    UserEnumAsset *enumAsset = world.GetData<UserEnumAsset>(tab.LoadedAssetHandle);
    if (!enumAsset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "UserEnum");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "UserEnum", tab.AssetPath.GetStem(),
                                           tab.AssetPath);
        enumAsset = world.GetData<UserEnumAsset>(tab.LoadedAssetHandle);
    }
    if (!enumAsset)
        return;

    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextColored(TEColor(0.95f, 0.75f, 0.25f, 1.0f), "User Enum: " + enumAsset->Name);
    bool isBitmask = enumAsset->IsBitmask;
    if (TimeGUI::Checkbox("Bitmask Flags", &isBitmask))
    {
        enumAsset->IsBitmask = isBitmask;
        enumAsset->RegisterInReflection();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (isBitmask)
    {
        if (EditorUtils::PrimaryButton("Auto Power-of-2"))
        {
            auto &entries = enumAsset->Entries;
            int64 bit = 1;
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
    if (EditorUtils::SuccessIconButton("Save Enum", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    static TEString s_NewEntryName = "";
    static int32 s_NewEntryValue = 0;
    if (isBitmask && s_NewEntryValue == 0)
        s_NewEntryValue = 1;

    TimeGUI::Text("Add Entry:");
    TimeGUI::BeginRow(6.0f);
    TimeGUI::InputText("##NewEnumEntry", s_NewEntryName, "Enumerator Name...");
    TimeGUI::DragInt("##NewEnumVal", &s_NewEntryValue);
    if (EditorUtils::SuccessIconButton("Add Entry", "UI/AddIcon"))
    {
        if (!s_NewEntryName.IsEmpty())
        {
            enumAsset->AddEntry(s_NewEntryName, TECast<int64>(s_NewEntryValue), s_NewEntryName);
            enumAsset->RegisterInReflection();
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            s_NewEntryName.Clear();
            if (isBitmask)
                s_NewEntryValue = (s_NewEntryValue <= 0) ? 1 : (s_NewEntryValue << 1);
            else
                ++s_NewEntryValue;
        }
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    auto &entries = enumAsset->Entries;
    TimeGUI::Text("Entries (" + TEString::FromUInt64(TECast<uint64>(entries.Num())) + "):");

    int32 removeIdx = -1;
    bool modified = false;

    if (entries.IsEmpty())
    {
        TimeGUI::TextMuted("No entries yet. Use Add Entry above.");
    }
    else
    {
        TimeGUI::TextMuted("Name | Display Name | Value | Actions");
        TimeGUI::Separator();

        for (size_t i = 0; i < entries.Num(); ++i)
        {
            TEEnumEntry &e = entries[i];
            TEString rowId = TEString::FromInt(TECast<int32>(i));
            TimeGUI::PushID(rowId);

            TimeGUI::BeginRow(6.0f);
            if (TimeGUI::InputText("##name", e.Name))
                modified = true;

            if (TimeGUI::InputText("##display", e.DisplayName))
                modified = true;

            int32 valInt = TECast<int32>(e.Value);
            if (TimeGUI::DragInt("##val", &valInt))
            {
                e.Value = TECast<int64>(valInt);
                modified = true;
            }
            if (isBitmask)
                TimeGUI::TextMuted("(" + TEString::FromInt64(e.Value) + ")");

            if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
            {
                removeIdx = TECast<int32>(i);
                modified = true;
            }
            TimeGUI::EndRow();

            TimeGUI::PopID();
        }
    }

    if (removeIdx >= 0)
        enumAsset->RemoveEntry(TECast<size_t>(removeIdx));

    if (modified)
    {
        enumAsset->RegisterInReflection();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

static AssetEditorDescriptorComponent BuildUserEnumEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "UserEnum";
    desc.Category = "Data";
    desc.Description = "User-defined reflected enum asset";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "UserEnum: " + name + "\nEntryCount: 0\n"; };
    desc.DrawEditorFn = &DrawUserEnumEditor;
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
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/UserEnumIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(UserEnum, BuildUserEnumEditorDesc)
