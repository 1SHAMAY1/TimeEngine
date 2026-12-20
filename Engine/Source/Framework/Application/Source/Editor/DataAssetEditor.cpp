#include "PreRequisites.h"
#include "DataAssetEditor.hpp"
#include "DataAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

void DataAssetEditor::DrawEditor(EditorTab &tab)
{
    auto dataAsset = DynamicCastRef<DataAsset>(tab.LoadedAsset);
    if (!dataAsset)
    {
        dataAsset = CreateRef<DataAsset>();
        dataAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = dataAsset;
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

    // Add Property Section (Unified Reflection Type Picker)
    TimeGUI::Text("Add Property:");
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::InputTextWithHint("##NewPropName", "Property Name...", s_NewPropName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(180.0f);
    EditorUtils::DrawTypePicker("DataAssetNewProp", s_SelectedTypeName, &s_SelectedContainer, TETypeFilter_All);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add Property", "UI/AddIcon"))
    {
        if (!s_NewPropName.empty())
        {
            DataPropertyValue prop = DataPropertyValue::CreateDefaultForType(s_SelectedTypeName, s_SelectedContainer);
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

    for (auto &[key, val] : dataAsset->GetAllProperties())
    {
        TimeGUI::PushID(key.c_str());

        TimeGUI::SetNextItemWidth(120.0f);
        TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f), "%s", key.c_str());
        TimeGUI::SameLine(150.0f);

        if (EditorUtils::DrawPropertyValueEditor("##val_" + key, val, &modified))
        {
            modified = true;
        }

        TimeGUI::SameLine();
        if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
        {
            propsToRemove.Add(key);
            modified = true;
        }

        TimeGUI::PopID();
    }

    for (const auto &propName : propsToRemove)
    {
        dataAsset->RemoveProperty(propName);
    }

    if (modified)
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void DataAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/DataAssetIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(DataAssetEditor);
