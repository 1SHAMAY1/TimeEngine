#include "RichTextTable.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

RichTextTable::RichTextTable() : TEDataTable("NewRichTextTable", "RichTextDataAsset")
{
    m_AssetTypeName = "RichTextTable";
    m_Description = "TimeEngine Rich Text Style Sheet Table";
}

RichTextTable::RichTextTable(const TEString &name) : TEDataTable(name, "RichTextDataAsset")
{
    m_AssetTypeName = "RichTextTable";
    m_Description = "TimeEngine Rich Text Style Sheet Table";
}

TERef<Asset> RichTextTable::Clone() const
{
    auto copy = CreateRef<RichTextTable>(m_Name);
    copy->m_RowOrder = m_RowOrder;
    for (const auto &[key, val] : m_Rows)
    {
        if (val)
            copy->m_Rows[key] = StaticCastRef<DataAsset>(val->Clone());
    }
    return copy;
}

RichTextStyle RichTextTable::GetStyle(const TEString &styleName, const RichTextStyle &fallbackStyle) const
{
    auto *found = m_Rows.Find(styleName);
    if (found && *found)
    {
        auto rtData = DynamicCastRef<RichTextDataAsset>(*found);
        if (rtData)
            return rtData->ToStyle();
    }
    return fallbackStyle;
}

void RichTextTable::SetStyle(const TEString &styleName, const RichTextStyle &style)
{
    auto rtData = CreateRef<RichTextDataAsset>(styleName);
    rtData->FromStyle(style);
    AddRow(styleName, rtData);
}

bool RichTextTable::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("RichTextTable: Failed to open file for reading: {0}", path);
        return false;
    }

    m_Handle = AssetRegistry::RegisterPath(path);
    ClearRows();

    return TEFileSystem::ForEachLine(path,
                                     [this](const TEString &line)
                                     {
                                         if (line.StartsWith("RichTextTable: "))
                                         {
                                             m_Name = line.Mid(15).Trim();
                                         }
                                         else if (line.StartsWith("DataTable: "))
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
                                                 auto rowAsset = CreateRef<RichTextDataAsset>(rowName);
                                                 rowAsset->DeserializeRowString(rowDataStr);
                                                 AddRow(rowName, rowAsset);
                                             }
                                             else
                                             {
                                                 auto rowAsset = CreateRef<RichTextDataAsset>(content);
                                                 AddRow(content, rowAsset);
                                             }
                                         }
                                         return true;
                                     });
}

bool RichTextTable::SaveToFile(const TEString &path)
{
    TEString content;
    content += "RichTextTable: " + m_Name + "\n";
    content += "RowDataType: " + m_RowDataTypeName + "\n";
    content += "RowCount: " + TEString::FromInt(TECast<int>(m_RowOrder.Num())) + "\n";

    for (const auto &rowName : m_RowOrder)
    {
        auto *rowPtr = m_Rows.Find(rowName);
        if (rowPtr && *rowPtr)
            content += "Row: " + rowName + "|" + (*rowPtr)->SerializeRowString() + "\n";
        else
            content += "Row: " + rowName + "|\n";
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("RichTextTable: Failed to open file for writing: {0}", path);
        return false;
    }
    return true;
}

bool RichTextTable::HasStyle(const TEString &styleName) const { return ContainsRow(styleName); }
