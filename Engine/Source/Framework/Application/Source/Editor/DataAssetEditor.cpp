#include "PreRequisites.h"
#include "DataAssetEditor.hpp"
#include "DataAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

void DataAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TERef<DataAsset> dataAsset = world.GetPayloadRef<DataAsset>(tab.LoadedAssetHandle);
    if (!dataAsset)
    {
        dataAsset = CreateRef<DataAsset>();
        bool loaded =
            !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) && dataAsset->LoadFromFile(tab.AssetPath);
        if (!loaded)
        {
            TEString stem = tab.AssetPath.IsEmpty() ? GetAssetType() : tab.AssetPath.GetStem();
            dataAsset->SetName(stem);
            dataAsset->SetDataAssetTypeName(GetAssetType());
            PopulateDefaultProperties(*dataAsset);
        }
        world.SetPayloadRef<DataAsset>(tab.LoadedAssetHandle, dataAsset);
    }
    if (!dataAsset)
        return;

    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "DataAsset: %s", dataAsset->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Type: %s)", dataAsset->GetDataAssetTypeName().c_str());

    TimeGUI::Separator();

    static TEString s_NewPropName = "";
    static TEString s_SelectedTypeName = "Float";
    static TEContainerKind s_SelectedContainer = TEContainerKind::Single;
    static TEString s_SelectedKeyType = "String";

    // Add Property Section (Unified Reflection Type Picker)
    TimeGUI::Text("Add Property:");
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::InputTextWithHint("##NewPropName", "Property Name...", s_NewPropName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(160.0f);
    EditorUtils::DrawTypePicker("DataAssetNewProp", s_SelectedTypeName, &s_SelectedContainer, TETypeFilter_All,
                                &s_SelectedKeyType);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add Property", "UI/AddIcon"))
    {
        if (!s_NewPropName.empty())
        {
            DataPropertyValue prop =
                DataPropertyValue::CreateDefaultForType(s_SelectedTypeName, s_SelectedContainer, s_SelectedKeyType);
            dataAsset->SetProperty(s_NewPropName, prop);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            s_NewPropName.Clear();
        }
    }

    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Asset", "UI/SaveIcon"))
    {
        if (dataAsset->SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        }
    }

    TimeGUI::Separator();
    TimeGUI::Text("Properties (%zu):", dataAsset->GetAllProperties().Num());

    TEArray<TEString> propsToRemove;
    bool modified = false;

    if (dataAsset->GetAllProperties().IsEmpty())
    {
        TimeGUI::TextDisabled("No properties yet. Use Add Property above.");
    }
    else if (TimeGUI::BeginTable("##DataAssetPropsTable", 3,
                                 TimeGUITableFlags_BordersInnerV | TimeGUITableFlags_SizingStretchProp |
                                     TimeGUITableFlags_RowBg))
    {
        TimeGUI::TableSetupColumn("Property", TimeGUITableColumnFlags_WidthStretch, 0.25f);
        TimeGUI::TableSetupColumn("Type", TimeGUITableColumnFlags_WidthStretch, 0.30f);
        TimeGUI::TableSetupColumn("Value", TimeGUITableColumnFlags_WidthStretch, 0.45f);

        for (auto &[key, val] : dataAsset->GetAllProperties())
        {
            TimeGUI::TableNextRow();
            TimeGUI::PushID(key.c_str());

            TimeGUI::TableNextColumn();
            TEString typeName = val.GetTypeName();
            TEVector2 cursorPos = TimeGUI::GetCursorScreenPos();
            TEColor typeCol = EditorUtils::GetTypeColor(typeName);
            TimeGUI::GetWindowDrawList().AddRectFilled(TEVector2(cursorPos.x, cursorPos.y + 3.0f),
                                                       TEVector2(cursorPos.x + 5.0f, cursorPos.y + 18.0f),
                                                       TimeGUI::ColorConvertFloat4ToU32(typeCol), 2.5f);
            TimeGUI::Dummy(TEVector2(8.0f, 18.0f));
            TimeGUI::SameLine();
            TimeGUI::AlignTextToFramePadding();
            TimeGUI::Text("%s", key.c_str());
            if (TimeGUI::IsItemHovered())
            {
                TEString tip = key + " (" + typeName + ")";
                TimeGUI::SetTooltip(tip.c_str());
            }

            TimeGUI::TableNextColumn();
            TEString editType = val.GetTypeName();
            TEContainerKind editContainer = val.Container;
            TEString editKeyType = val.GetKeyTypeName();
            TimeGUI::SetNextItemWidth(115.0f);
            if (EditorUtils::DrawTypePicker("DataPropType_" + key, editType, &editContainer, TETypeFilter_All,
                                            &editKeyType))
            {
                val = DataPropertyValue::CreateDefaultForType(editType, editContainer, editKeyType);
                modified = true;
            }

            TimeGUI::TableNextColumn();
            float32 availW = TimeGUI::GetContentRegionAvail().x;
            float32 fieldW = Max(80.0f, availW - 34.0f);
            TimeGUI::SetNextItemWidth(fieldW);
            if (EditorUtils::DrawPropertyValueEditor("##val_" + key, val, &modified))
            {
                modified = true;
            }
            TimeGUI::SameLine();
            if (EditorUtils::DangerIconButton("##del_" + key, "UI/DeleteIcon"))
            {
                propsToRemove.Add(key);
                modified = true;
            }

            TimeGUI::PopID();
        }
        TimeGUI::EndTable();
    }

    for (const auto &propName : propsToRemove)
    {
        dataAsset->RemoveProperty(propName);
    }

    if (modified)
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (HasPreview())
    {
        TimeGUI::Separator();
        OnDrawPreview(tab);
    }

    if (HasCustomPanel())
    {
        TimeGUI::Separator();
        OnDrawCustomPanel(tab);
    }
}

bool DataAssetEditor::SaveTab(EditorTab &tab)
{
    TERef<DataAsset> dataAsset = AssetWorld::Get().GetPayloadRef<DataAsset>(tab.LoadedAssetHandle);
    if (!dataAsset)
        return false;
    if (dataAsset->SaveToFile(tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

void DataAssetEditor::PopulateDefaultProperties(DataAsset &asset) const
{
    if (!asset.GetAllProperties().IsEmpty())
        return;

    DataPropertyValue displayName = DataPropertyValue::CreateDefaultForType("String", TEContainerKind::Single);
    displayName.SetStringVal(asset.GetName());
    asset.SetProperty("DisplayName", displayName);

    DataPropertyValue enabled = DataPropertyValue::CreateDefaultForType("Bool", TEContainerKind::Single);
    enabled.BoolVal = true;
    asset.SetProperty("Enabled", enabled);
}

void DataAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/DataAssetIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(DataAssetEditor);
