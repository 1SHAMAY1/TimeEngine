#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "TEDataTable.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"

static void DrawDataTableEditor(AssetEditorTabComponent &tab)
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

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "DataTable: " + dataTable->GetName());
    TimeGUI::TextMuted("(Rows: " + TEString::FromUInt64(TECast<uint64>(dataTable->GetRowCount())) + ")");

    TEString rowTypeName = dataTable->GetRowDataTypeName();
    TimeGUI::TextMuted("| Row Struct:");
    if (EditorUtils::DrawTypePicker("##RowSchemaType", rowTypeName, nullptr, TETypeFilter_Struct))
    {
        dataTable->SetRowDataTypeName(rowTypeName);
        dataTable->SyncAllRowsToSchema();
        modified = true;
    }
    TimeGUI::EndRow();

    const TEStruct *rowStruct = TEReflectionRegistry::Get().FindStruct(dataTable->GetRowDataTypeName());
    TimeGUI::Separator();

    static TEString s_NewRowName = "";

    TimeGUI::BeginRow(6.0f);
    if (rowStruct)
    {
        TimeGUI::InputText("##NewRowName", s_NewRowName, "New Row Key / Name");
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
    }

    if (EditorUtils::SuccessIconButton("Save Table", "UI/SaveIcon"))
    {
        if (dataTable->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    if (EditorUtils::PrimaryIconButton("Export to CSV", "UI/SaveIcon"))
    {
        TEString csvPath = PlatformUtils::SaveFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.empty())
            dataTable->ExportToCSV(csvPath);
    }

    if (EditorUtils::PrimaryIconButton("Import from CSV", "UI/ImportIcon"))
    {
        TEString csvPath = PlatformUtils::OpenFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.empty())
        {
            dataTable->ImportFromCSV(csvPath);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    if (!rowStruct)
    {
        TimeGUI::TextMuted("Select a Row Struct above (create a .testruct asset, TScript struct, or C++ TE_STRUCT) "
                           "to define columns and add rows.");
        return;
    }

    TEArray<TEString> rowNames = dataTable->GetRowNames();
    TEString rowToDelete = "";

    TimeGUI::BeginPanel("DataTableStructGrid", TEVector2(0.0f, 0.0f), true);
    for (size_t i = 0; i < rowNames.Num(); ++i)
    {
        const auto &rowName = rowNames[i];
        auto rowAsset = dataTable->GetRow(rowName);
        if (!rowAsset)
            continue;

        dataTable->ApplyRowSchema(*rowAsset);

        TimeGUI::PushID(static_cast<int>(i));
        TimeGUI::BeginRow(8.0f);
        TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f), rowName);

        for (size_t f = 0; f < rowStruct->Properties.Num(); ++f)
        {
            const TEProperty &prop = rowStruct->Properties[f];
            auto *valPtr = rowAsset->GetAllProperties().Find(prop.GetName());
            if (valPtr)
            {
                TEString cellId = prop.GetName() + "##" + rowName;
                if (EditorUtils::DrawPropertyValueEditor(cellId, *valPtr, &modified))
                    modified = true;
            }
        }

        if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
            rowToDelete = rowName;
        TimeGUI::EndRow();
        TimeGUI::PopID();
    }
    TimeGUI::EndPanel();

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

static AssetEditorDescriptorComponent BuildDataTableEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "DataTable";
    desc.Category = "Data";
    desc.Description = "Structured tabular spreadsheet data";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.SupportsReimport = true;
    desc.ImportExtensions = {".csv"};
    desc.CanImportExtensionFn = [](const TEString &sourceExt)
    { return sourceExt.Equals(".csv", ESearchCase::IgnoreCase); };
    desc.InitImportConfigFn = [](AssetImportConfig &config) { config.IsDataTable = true; };
    desc.DrawImportSettingsFn = [](AssetImportConfig &config)
    {
        TimeGUI::Text("CSV delimiter is automatically parsed into Columns and Rows.");
        TimeGUI::Checkbox("Import as Data Table (.teasset)", &config.IsDataTable);
    };
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "DataTable: " + name + "\nColumnCount: 0\nRowCount: 0\n"; };
    desc.DrawEditorFn = &DrawDataTableEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab) -> bool
    {
        TERef<TEDataTable> dataTable = AssetWorld::Get().GetPayloadRef<TEDataTable>(tab.LoadedAssetHandle);
        if (!dataTable || tab.AssetPath.IsEmpty())
            return false;
        if (dataTable->SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/DataTableIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(DataTable, BuildDataTableEditorDesc)
