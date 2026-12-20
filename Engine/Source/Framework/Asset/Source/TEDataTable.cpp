#include "PreRequisites.h"
#include "TEDataTable.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(TEDataTable);

TEDataTable::TEDataTable() {}

TEDataTable::TEDataTable(const TEString &name, const TEString &rowDataTypeName)
    : m_Name(name), m_RowDataTypeName(rowDataTypeName)
{
}

TERef<Asset> TEDataTable::Clone() const
{
    auto copy = CreateRef<TEDataTable>(m_Name, m_RowDataTypeName);
    copy->m_RowOrder = m_RowOrder;
    for (const auto &pair : m_Rows)
    {
        if (pair.second)
            copy->m_Rows[pair.first] = StaticCastRef<DataAsset>(pair.second->Clone());
    }
    return copy;
}

bool TEDataTable::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("TEDataTable: Failed to open file for reading: {0}", path);
        return false;
    }

    m_Handle = AssetRegistry::RegisterPath(path);
    ClearRows();

    bool success =
        TEFileSystem::ForEachLine(path,
                                  [this](const TEString &line)
                                  {
                                      if (line.StartsWith("DataTable: "))
                                      {
                                          m_Name = line.Mid(11).Trim();
                                      }
                                      else if (line.StartsWith("RowDataType: "))
                                      {
                                          m_RowDataTypeName = line.Mid(13).Trim();
                                      }
                                      else if (line.StartsWith("Row: "))
                                      {
                                          TEString content = line.Mid(5);
                                          int pipePos = content.Find("|");
                                          if (pipePos >= 0)
                                          {
                                              TEString rowName = content.Left(pipePos);
                                              TEString rowDataStr = content.Mid(pipePos + 1);

                                              auto dataAsset = CreateRef<DataAsset>(rowName, m_RowDataTypeName);
                                              dataAsset->DeserializeRowString(rowDataStr);
                                              AddRow(rowName, dataAsset);
                                          }
                                          else
                                          {
                                              auto dataAsset = CreateRef<DataAsset>(content, m_RowDataTypeName);
                                              AddRow(content, dataAsset);
                                          }
                                      }
                                      return true;
                                  });

    if (success)
        SyncAllRowsToSchema();
    return success;
}

bool TEDataTable::SaveToFile(const TEString &path)
{
    TEString content;
    content += "DataTable: " + m_Name + "\n";
    content += "RowDataType: " + m_RowDataTypeName + "\n";
    content += "RowCount: " + TEString::FromInt(static_cast<int>(m_RowOrder.Num())) + "\n";

    for (const auto &rowName : m_RowOrder)
    {
        auto *rowPtr = m_Rows.Find(rowName);
        if (rowPtr && *rowPtr)
        {
            content += "Row: " + rowName + "|" + (*rowPtr)->SerializeRowString() + "\n";
        }
        else
        {
            content += "Row: " + rowName + "|\n";
        }
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("TEDataTable: Failed to open file for writing: {0}", path);
        return false;
    }
    return true;
}

void TEDataTable::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SaveToFile(path);
}

bool TEDataTable::ContainsRow(const TEString &rowName) const { return m_Rows.Find(rowName) != nullptr; }

TERef<DataAsset> TEDataTable::GetRow(const TEString &rowName) const
{
    auto *found = m_Rows.Find(rowName);
    return found ? *found : nullptr;
}

bool TEDataTable::TryGetRow(const TEString &rowName, TERef<DataAsset> &outRow) const
{
    auto *found = m_Rows.Find(rowName);
    if (!found || !*found)
    {
        outRow.Reset();
        return false;
    }
    outRow = *found;
    return true;
}

bool TEDataTable::TryGetRowProperty(const TEString &rowName, const TEString &propName,
                                    DataPropertyValue &outValue) const
{
    TERef<DataAsset> row;
    if (!TryGetRow(rowName, row))
        return false;
    auto *prop = row->GetAllProperties().Find(propName);
    if (!prop)
        return false;
    outValue = *prop;
    return true;
}

void TEDataTable::ForEachRow(const TEFunction<bool(const TEString &, const TERef<DataAsset> &)> &callback) const
{
    if (!callback)
        return;
    for (size_t i = 0; i < m_RowOrder.Num(); ++i)
    {
        const TEString &rowName = m_RowOrder[i];
        auto *found = m_Rows.Find(rowName);
        if (found && *found)
        {
            if (!callback(rowName, *found))
                break;
        }
    }
}

void TEDataTable::ApplyRowSchema(DataAsset &row) const
{
    const TEStruct *rowStruct = TEReflectionRegistry::Get().FindStruct(m_RowDataTypeName);
    if (!rowStruct)
        return;
    auto &props = row.GetAllProperties();
    for (size_t f = 0; f < rowStruct->Properties.Num(); ++f)
    {
        const TEProperty &prop = rowStruct->Properties[f];
        if (props.Find(prop.GetName()) == nullptr)
        {
            props.Add(prop.GetName(),
                      DataPropertyValue::CreateDefaultForType(prop.GetTypeName(), prop.GetContainerKind()));
        }
    }
}

void TEDataTable::SyncAllRowsToSchema()
{
    const TEStruct *rowStruct = TEReflectionRegistry::Get().FindStruct(m_RowDataTypeName);
    if (!rowStruct)
        return;
    for (size_t i = 0; i < m_RowOrder.Num(); ++i)
    {
        auto *found = m_Rows.Find(m_RowOrder[i]);
        if (found && *found)
            ApplyRowSchema(*(*found));
    }
}

bool TEDataTable::ReadRowIntoStruct(const TEString &rowName, void *outStruct) const
{
    if (!outStruct)
        return false;
    const TEStruct *rowStruct = TEReflectionRegistry::Get().FindStruct(m_RowDataTypeName);
    if (!rowStruct)
        return false;
    TERef<DataAsset> row;
    if (!TryGetRow(rowName, row))
        return false;
    const auto &props = row->GetAllProperties();
    for (size_t f = 0; f < rowStruct->Properties.Num(); ++f)
    {
        const TEProperty &prop = rowStruct->Properties[f];
        const auto *val = props.Find(prop.GetName());
        if (val)
        {
            prop.FromString(outStruct, val->ToString());
        }
    }
    return true;
}

void TEDataTable::AddRow(const TEString &rowName, const TERef<DataAsset> &rowData)
{
    if (ContainsRow(rowName))
        return;

    m_Rows.Add(rowName, rowData);
    m_RowOrder.Add(rowName);
}

bool TEDataTable::RemoveRow(const TEString &rowName)
{
    if (!ContainsRow(rowName))
        return false;

    m_Rows.Remove(rowName);
    for (size_t i = 0; i < m_RowOrder.Num(); ++i)
    {
        if (m_RowOrder[i] == rowName)
        {
            m_RowOrder.RemoveAt(i);
            break;
        }
    }
    return true;
}

void TEDataTable::ClearRows()
{
    m_Rows.Clear();
    m_RowOrder.Clear();
}

bool TEDataTable::ExportToCSV(const TEString &csvPath) const
{
    if (m_RowOrder.empty())
    {
        return TEFileSystem::WriteAllText(csvPath, "");
    }

    auto firstRow = GetRow(m_RowOrder[0]);
    if (!firstRow)
    {
        return TEFileSystem::WriteAllText(csvPath, "");
    }

    TEArray<TEString> propNames;
    for (const auto &pair : firstRow->GetAllProperties())
    {
        propNames.push_back(pair.first);
    }

    TEString content = "RowName";
    for (const auto &prop : propNames)
    {
        content += "," + prop;
    }
    content += "\n";

    for (const auto &rowName : m_RowOrder)
    {
        auto rowData = GetRow(rowName);
        if (!rowData)
            continue;

        content += rowName;
        for (const auto &prop : propNames)
        {
            content += "," + rowData->GetString(prop);
        }
        content += "\n";
    }

    return TEFileSystem::WriteAllText(csvPath, content);
}

bool TEDataTable::ImportFromCSV(const TEString &csvPath)
{
    if (!TEFileSystem::Exists(csvPath))
        return false;

    ClearRows();
    TEArray<TEString> columns;
    bool isFirstLine = true;

    TEFileSystem::ForEachLine(csvPath,
                              [this, &columns, &isFirstLine](const TEString &line)
                              {
                                  auto parts = line.Split(",");
                                  if (isFirstLine)
                                  {
                                      isFirstLine = false;
                                      columns = parts;
                                      return true;
                                  }

                                  if (parts.empty())
                                      return true;

                                  TEString rowName = parts[0];
                                  auto dataAsset = CreateRef<DataAsset>(rowName, m_RowDataTypeName);

                                  for (size_t i = 1; i < parts.size() && i < columns.size(); ++i)
                                  {
                                      dataAsset->SetString(columns[i], parts[i]);
                                  }

                                  AddRow(rowName, dataAsset);
                                  return true;
                              });

    SyncAllRowsToSchema();
    return true;
}

bool TEDataTable::ImportFromSource(const TEString &sourceFilePath, const AssetImportConfig &config,
                                  const TEString &destinationAssetPath)
{
    m_Name = destinationAssetPath.GetStem();
    if (!ImportFromCSV(sourceFilePath))
    {
        return false;
    }
    return SaveToFile(destinationAssetPath);
}

// -----------------------------------------------------------------------------
// TScript Gameplay Bridge Functions (Registered in TEReflectionRegistry)
// -----------------------------------------------------------------------------
namespace
{
    template <typename TAsset> TERef<TAsset> ResolveAssetArg(const TScriptValue &arg)
    {
        AssetHandle handle = 0;
        if (arg.IsNumber())
        {
            handle = static_cast<AssetHandle>(arg.AsNumber());
        }
        else if (arg.IsString() && !arg.AsString().IsEmpty())
        {
            handle = AssetManager::LoadAsset(arg.AsString());
        }
        return handle != 0 ? AssetManager::GetAsset<TAsset>(handle) : nullptr;
    }

    TScriptValue PropertyValueToScriptValue(const DataPropertyValue &val)
    {
        switch (val.Type)
        {
        case EDataPropertyType::Bool:
            return TScriptValue::Bool(val.BoolVal);
        case EDataPropertyType::Int:
            return TScriptValue::Number(static_cast<double>(val.IntVal));
        case EDataPropertyType::Int64:
            return TScriptValue::Number(static_cast<double>(val.Int64Val));
        case EDataPropertyType::Float:
            return TScriptValue::Number(static_cast<double>(val.FloatVal));
        case EDataPropertyType::Double:
            return TScriptValue::Number(val.DoubleVal);
        case EDataPropertyType::Enum:
            return TScriptValue::Number(static_cast<double>(val.EnumVal));
        case EDataPropertyType::AssetHandle:
            return TScriptValue::Number(static_cast<double>(val.HandleVal));
        case EDataPropertyType::Vector2:
            return TScriptValue::Vec2(val.Vec2Val);
        case EDataPropertyType::String:
            return TScriptValue::String(val.GetStringVal());
        default:
            return TScriptValue::String(val.ToString());
        }
    }
}

TE_FUNCTION_LAMBDA("DataTableRowCount",
                   [](const TEArray<TScriptValue> &args) -> TScriptValue
                   {
                       if (args.Num() < 1)
                           return TScriptValue::Number(0.0);
                       auto table = ResolveAssetArg<TEDataTable>(args[0]);
                       return TScriptValue::Number(table ? static_cast<double>(table->GetRowCount()) : 0.0);
                   });

TE_FUNCTION_LAMBDA("DoesDataTableRowExist",
                   [](const TEArray<TScriptValue> &args) -> TScriptValue
                   {
                       if (args.Num() < 2)
                           return TScriptValue::Bool(false);
                       auto table = ResolveAssetArg<TEDataTable>(args[0]);
                       return TScriptValue::Bool(table ? table->ContainsRow(args[1].ToString()) : false);
                   });

TE_FUNCTION_LAMBDA("GetDataTableRowNameAt",
                   [](const TEArray<TScriptValue> &args) -> TScriptValue
                   {
                       if (args.Num() < 2)
                           return TScriptValue::String("");
                       auto table = ResolveAssetArg<TEDataTable>(args[0]);
                       if (!table)
                           return TScriptValue::String("");
                       auto names = table->GetRowNames();
                       int idx = static_cast<int>(args[1].AsNumber());
                       if (idx < 0 || static_cast<size_t>(idx) >= names.Num())
                           return TScriptValue::String("");
                       return TScriptValue::String(names[idx]);
                   });

TE_FUNCTION_LAMBDA("GetDataTableRowNames",
                   [](const TEArray<TScriptValue> &args) -> TScriptValue
                   {
                       if (args.Num() < 1)
                           return TScriptValue::String("");
                       auto table = ResolveAssetArg<TEDataTable>(args[0]);
                       if (!table)
                           return TScriptValue::String("");
                       auto names = table->GetRowNames();
                       TEString joined;
                       for (size_t i = 0; i < names.Num(); ++i)
                       {
                           if (i > 0)
                               joined += ",";
                           joined += names[i];
                       }
                       return TScriptValue::String(joined);
                   });

TE_FUNCTION_LAMBDA("GetDataTableField",
                   [](const TEArray<TScriptValue> &args) -> TScriptValue
                   {
                       if (args.Num() < 3)
                           return TScriptValue::Nil();
                       auto table = ResolveAssetArg<TEDataTable>(args[0]);
                       if (!table)
                           return TScriptValue::Nil();
                       DataPropertyValue val;
                       if (!table->TryGetRowProperty(args[1].ToString(), args[2].ToString(), val))
                           return TScriptValue::Nil();
                       return PropertyValueToScriptValue(val);
                   });

TE_FUNCTION_LAMBDA("GetDataAssetProperty",
                   [](const TEArray<TScriptValue> &args) -> TScriptValue
                   {
                       if (args.Num() < 2)
                           return TScriptValue::Nil();
                       auto asset = ResolveAssetArg<DataAsset>(args[0]);
                       if (!asset)
                           return TScriptValue::Nil();
                       auto *prop = asset->GetAllProperties().Find(args[1].ToString());
                       if (!prop)
                           return TScriptValue::Nil();
                       return PropertyValueToScriptValue(*prop);
                   });
