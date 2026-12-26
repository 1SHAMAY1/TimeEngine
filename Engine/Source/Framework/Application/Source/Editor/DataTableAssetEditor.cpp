#include "PreRequisites.h"
#include "DataTableAssetEditor.hpp"
#include "TEDataTable.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"

void DataTableAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TERef<TEDataTable> dataTable = world.GetPayloadRef<TEDataTable>(tab.LoadedAssetHandle);
    if (!dataTable)
    {
        dataTable = CreateRef<TEDataTable>();
        dataTable->LoadFromFile(tab.AssetPath);
        world.SetPayloadRef<TEDataTable>(tab.LoadedAssetHandle, dataTable);
    }
    if (!dataTable)
        return;

    bool modified = false;

    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "DataTable: %s", dataTable->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Rows: %zu)", dataTable->GetRowCount());

    // Row Schema Picker (strictly UE5-style: pick a TEStruct)
    TEString rowTypeName = dataTable->GetRowDataTypeName();
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("| Row Struct:");
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(200.0f);
    if (EditorUtils::DrawTypePicker("##RowSchemaType", rowTypeName, nullptr, TETypeFilter_Struct))
    {
        dataTable->SetRowDataTypeName(rowTypeName);
        dataTable->SyncAllRowsToSchema();
        modified = true;
    }

    const TEStruct *rowStruct = TEReflectionRegistry::Get().FindStruct(dataTable->GetRowDataTypeName());

    TimeGUI::Separator();

    static TEString s_NewRowName = "";

    // Toolbar & Controls
    if (rowStruct)
    {
        TimeGUI::SetNextItemWidth(180.0f);
        TimeGUI::InputTextWithHint("##NewRowName", "New Row Key / Name", s_NewRowName);
        TimeGUI::SameLine();
        if (EditorUtils::SuccessIconButton("Add Row", "UI/AddIcon"))
        {
            if (!s_NewRowName.empty())
            {
                auto dataAsset = CreateRef<DataAsset>(s_NewRowName, dataTable->GetRowDataTypeName());
                dataTable->ApplyRowSchema(*dataAsset);
                dataTable->AddRow(s_NewRowName, dataAsset);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                s_NewRowName.Clear();
            }
        }
        TimeGUI::SameLine();
    }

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

    TimeGUI::Separator();

    if (!rowStruct)
    {
        TimeGUI::TextDisabled("Select a Row Struct above (create a .testruct asset, TScript struct, or C++ TE_STRUCT) "
                              "to define columns and add rows.");
        return;
    }

    // Table / Grid Viewer (strictly struct-driven like UE5 UDataTable)
    TEArray<TEString> rowNames = dataTable->GetRowNames();
    TEString rowToDelete = "";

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

            dataTable->ApplyRowSchema(*rowAsset);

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
    TimeGUI::Checkbox("Import as Data Table (.teasset)", &config.IsDataTable);
}

TE_REGISTER_ASSET_EDITOR(DataTableAssetEditor);
