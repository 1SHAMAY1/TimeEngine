#include "PreRequisites.h"
#include "DataTableAssetEditor.hpp"
#include "TEDataTable.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"

namespace
{
    void EnsureRowMatchesStruct(DataAsset &row, const TEStruct &rowStruct)
    {
        auto &props = row.GetAllProperties();
        for (size_t f = 0; f < rowStruct.Properties.Num(); ++f)
        {
            const TEProperty &prop = rowStruct.Properties[f];
            if (props.Find(prop.GetName()) == nullptr)
            {
                DataPropertyValue defaultVal =
                    DataPropertyValue::CreateDefaultForType(prop.GetTypeName(), prop.GetContainerKind());
                props.Add(prop.GetName(), defaultVal);
            }
        }
    }
}

void DataTableAssetEditor::DrawEditor(EditorTab &tab)
{
    auto dataTable = DynamicCastRef<TEDataTable>(tab.LoadedAsset);
    if (!dataTable)
    {
        dataTable = CreateRef<TEDataTable>();
        dataTable->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = dataTable;
    }
    if (!dataTable)
        return;

    bool modified = false;

    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "DataTable: %s", dataTable->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Rows: %zu)", dataTable->GetRowCount());

    // Row Schema Picker (UE5-style: pick a Struct or DataAsset type)
    TEString rowTypeName = dataTable->GetRowDataTypeName();
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("| Row Type:");
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(200.0f);
    if (EditorUtils::DrawTypePicker("##RowSchemaType", rowTypeName, nullptr,
                                    TETypeFilter_Struct | TETypeFilter_Asset))
    {
        dataTable->SetRowDataTypeName(rowTypeName);
        modified = true;

        const TEStruct *newStruct = TEReflectionRegistry::Get().FindStruct(rowTypeName);
        if (newStruct)
        {
            TEArray<TEString> existingRows = dataTable->GetRowNames();
            for (size_t i = 0; i < existingRows.Num(); ++i)
            {
                auto rowAsset = dataTable->GetRow(existingRows[i]);
                if (rowAsset)
                    EnsureRowMatchesStruct(*rowAsset, *newStruct);
            }
        }
    }

    const TEStruct *rowStruct = TEReflectionRegistry::Get().FindStruct(dataTable->GetRowDataTypeName());

    TimeGUI::Separator();

    static TEString s_NewRowName = "";
    static TEString s_NewPropName = "";
    static TEString s_NewPropType = "Float";
    static TEContainerKind s_NewPropContainer = TEContainerKind::Single;

    // Toolbar & Controls
    TimeGUI::SetNextItemWidth(180.0f);
    TimeGUI::InputTextWithHint("##NewRowName", "New Row Key / Name", s_NewRowName);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add Row", "UI/AddIcon"))
    {
        if (!s_NewRowName.empty())
        {
            auto dataAsset = CreateRef<DataAsset>(s_NewRowName, dataTable->GetRowDataTypeName());
            if (rowStruct)
                EnsureRowMatchesStruct(*dataAsset, *rowStruct);
            dataTable->AddRow(s_NewRowName, dataAsset);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            s_NewRowName.Clear();
        }
    }

    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Table", "UI/SaveIcon"))
    {
        if (dataTable->SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        }
    }

    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Export to CSV", "UI/SaveIcon"))
    {
        TEString csvPath = PlatformUtils::SaveFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.empty())
        {
            dataTable->ExportToCSV(csvPath);
        }
    }

    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Import from CSV", "UI/ImportIcon"))
    {
        TEString csvPath = PlatformUtils::OpenFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.empty())
        {
            dataTable->ImportFromCSV(csvPath);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    // Free-form mode: allow adding custom properties to every row
    if (!rowStruct)
    {
        TimeGUI::Separator();
        TimeGUI::TextDisabled("Add Column / Property:");
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(150.0f);
        TimeGUI::InputTextWithHint("##NewPropName", "Property Name", s_NewPropName);
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(170.0f);
        EditorUtils::DrawTypePicker("##NewPropType", s_NewPropType, &s_NewPropContainer, TETypeFilter_All);
        TimeGUI::SameLine();
        if (EditorUtils::PrimaryIconButton("Add Field", "UI/AddIcon"))
        {
            if (!s_NewPropName.IsEmpty())
            {
                TEArray<TEString> existingRows = dataTable->GetRowNames();
                for (size_t i = 0; i < existingRows.Num(); ++i)
                {
                    auto rowAsset = dataTable->GetRow(existingRows[i]);
                    if (rowAsset && rowAsset->GetAllProperties().Find(s_NewPropName) == nullptr)
                    {
                        rowAsset->GetAllProperties().Add(
                            s_NewPropName,
                            DataPropertyValue::CreateDefaultForType(s_NewPropType, s_NewPropContainer));
                    }
                }
                s_NewPropName.Clear();
                modified = true;
            }
        }
    }

    TimeGUI::Separator();

    // Table / Grid Viewer
    TEArray<TEString> rowNames = dataTable->GetRowNames();
    TEString rowToDelete = "";

    if (rowStruct)
    {
        // Struct-driven spreadsheet view (UE5 UDataTable style)
        int colCount = static_cast<int>(rowStruct->Properties.Num()) + 2; // Row Name + Fields + Actions
        if (TimeGUI::BeginTable("DataTableStructGrid", colCount,
                                TimeGUITableFlags_Borders | TimeGUITableFlags_RowBg | TimeGUITableFlags_Resizable |
                                    TimeGUITableFlags_ScrollY | TimeGUITableFlags_ScrollX))
        {
            TimeGUI::TableSetupColumn("Row Name", TimeGUITableColumnFlags_WidthFixed, 140.0f);
            for (size_t f = 0; f < rowStruct->Properties.Num(); ++f)
            {
                const TEProperty &prop = rowStruct->Properties[f];
                TEString header = prop.GetName() + " (" + prop.GetTypeName() + ")";
                TimeGUI::TableSetupColumn(header.c_str(), TimeGUITableColumnFlags_WidthStretch);
            }
            TimeGUI::TableSetupColumn("Actions", TimeGUITableColumnFlags_WidthFixed, 80.0f);
            TimeGUI::TableHeadersRow();

            for (size_t i = 0; i < rowNames.Num(); ++i)
            {
                const auto &rowName = rowNames[i];
                auto rowAsset = dataTable->GetRow(rowName);
                if (!rowAsset)
                    continue;

                EnsureRowMatchesStruct(*rowAsset, *rowStruct);

                TimeGUI::TableNextRow();
                TimeGUI::TableNextColumn();
                TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f), "%s", rowName.c_str());

                TimeGUI::PushID(static_cast<int>(i));
                for (size_t f = 0; f < rowStruct->Properties.Num(); ++f)
                {
                    const TEProperty &prop = rowStruct->Properties[f];
                    TimeGUI::TableNextColumn();
                    auto *valPtr = rowAsset->GetAllProperties().Find(prop.GetName());
                    if (valPtr)
                    {
                        TEString cellId = "##" + prop.GetName();
                        if (EditorUtils::DrawPropertyValueEditor(cellId, *valPtr, &modified))
                            modified = true;
                    }
                }
                TimeGUI::PopID();

                TimeGUI::TableNextColumn();
                TimeGUI::PushID(static_cast<int>(i + 10000));
                if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
                    rowToDelete = rowName;
                TimeGUI::PopID();
            }

            TimeGUI::EndTable();
        }
    }
    else if (TimeGUI::BeginTable("DataTableGrid", 4,
                                 TimeGUITableFlags_Borders | TimeGUITableFlags_RowBg | TimeGUITableFlags_Resizable |
                                     TimeGUITableFlags_ScrollY))
    {
        TimeGUI::TableSetupColumn("Row Name", TimeGUITableColumnFlags_WidthFixed, 150.0f);
        TimeGUI::TableSetupColumn("Properties Summary", TimeGUITableColumnFlags_WidthStretch);
        TimeGUI::TableSetupColumn("Edit Properties", TimeGUITableColumnFlags_WidthStretch);
        TimeGUI::TableSetupColumn("Actions", TimeGUITableColumnFlags_WidthFixed, 80.0f);
        TimeGUI::TableHeadersRow();

        for (size_t i = 0; i < rowNames.Num(); ++i)
        {
            const auto &rowName = rowNames[i];
            auto rowAsset = dataTable->GetRow(rowName);

            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f), "%s", rowName.c_str());

            TimeGUI::TableNextColumn();
            if (rowAsset)
            {
                TEString summary;
                for (const auto &[key, val] : rowAsset->GetAllProperties())
                {
                    summary += key.c_str();
                    summary += "=";
                    summary += val.ToString();
                    summary += "  ";
                }
                TimeGUI::TextUnformatted(summary.empty() ? "(Empty)" : summary.c_str());
            }

            TimeGUI::TableNextColumn();
            if (rowAsset)
            {
                TimeGUI::PushID(static_cast<int>(i));
                for (auto &[key, val] : rowAsset->GetAllProperties())
                {
                    TimeGUI::Text("%s:", key.c_str());
                    TimeGUI::SameLine();
                    TEString inputLabel = "##" + key;
                    TimeGUI::SetNextItemWidth(100.0f);
                    if (EditorUtils::DrawPropertyValueEditor(inputLabel, val, &modified))
                    {
                        modified = true;
                    }
                    TimeGUI::SameLine();
                }
                TimeGUI::PopID();
            }

            TimeGUI::TableNextColumn();
            TimeGUI::PushID(static_cast<int>(i + 1000));
            if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
            {
                rowToDelete = rowName;
            }
            TimeGUI::PopID();
        }

        TimeGUI::EndTable();
    }

    if (!rowToDelete.IsEmpty())
    {
        dataTable->RemoveRow(rowToDelete);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    else if (modified)
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void DataTableAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/DataTableIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float h = max.y - min.y;
    float pad = w * 0.12f;

    // Card background in Indigo/Navy
    dl.AddRectFilled(min, max, TIMEGUI_COL32(30, 90, 180, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(20, 25, 38, 255), 2.0f);

    // Table Header Row
    float rowH = (iMax.y - iMin.y) * 0.30f;
    dl.AddRectFilled(iMin, TEVector2(iMax.x, iMin.y + rowH), TIMEGUI_COL32(50, 130, 220, 255), 2.0f);
    // Table Grid Lines
    float midX = (iMin.x + iMax.x) * 0.5f;
    dl.AddLine(TEVector2(midX, iMin.y), TEVector2(midX, iMax.y), TIMEGUI_COL32(100, 160, 240, 200), 1.0f);
    float row2Y = iMin.y + rowH + (iMax.y - iMin.y - rowH) * 0.5f;
    dl.AddLine(TEVector2(iMin.x, row2Y), TEVector2(iMax.x, row2Y), TIMEGUI_COL32(100, 160, 240, 200), 1.0f);
    */
}

void DataTableAssetEditor::DrawImportSettings(AssetImportConfig &config)
{
    TimeGUI::Text("CSV delimiter is automatically parsed into Columns and Rows.");
    TimeGUI::Checkbox("Import as Data Table (.tedatatable)", &config.IsDataTable);
}

TE_REGISTER_ASSET_EDITOR(DataTableAssetEditor);
