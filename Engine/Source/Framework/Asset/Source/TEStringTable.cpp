#include "PreRequisites.h"
#include "TEStringTable.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TEStringTable::TEStringTable() {}

TEStringTable::TEStringTable(const TEString &name, const TEString &defaultCulture)
    : m_Name(name), m_DefaultCulture(defaultCulture)
{
}

bool TEStringTable::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("TEStringTable: Failed to open file for reading: {0}", path);
        return false;
    }

    m_Entries.Clear();

    bool success = TEFileSystem::ForEachLine(path,
                                             [this](const TEString &line)
                                             {
                                                 if (line.StartsWith("StringTable: "))
                                                 {
                                                     m_Name = line.Mid(13).Trim();
                                                 }
                                                 else if (line.StartsWith("DefaultCulture: "))
                                                 {
                                                     m_DefaultCulture = line.Mid(16).Trim();
                                                 }
                                                 else if (line.StartsWith("Entry: "))
                                                 {
                                                     TEString content = line.Mid(7);
                                                     auto parts = content.Split("|");
                                                     if (parts.size() >= 4)
                                                     {
                                                         StringTableEntry entry;
                                                         entry.Namespace = parts[0];
                                                         entry.Key = parts[1];
                                                         entry.Culture = parts[2];
                                                         entry.Translation = parts[3];
                                                         entry.Comment = (parts.size() > 4) ? parts[4] : "";
                                                         m_Entries.Add(entry);
                                                     }
                                                 }
                                                 return true;
                                             });

    if (!success)
        return false;

    SyncToLocalizationManager();
    return true;
}

bool TEStringTable::SaveToFile(const TEString &path)
{
    TEString out;
    out += "StringTable: " + m_Name + "\n";
    out += "DefaultCulture: " + m_DefaultCulture + "\n";
    out += "EntryCount: " + TEString::FromInt((int64_t)m_Entries.Num()) + "\n";

    for (const auto &entry : m_Entries)
    {
        out += "Entry: " + entry.Namespace + "|" + entry.Key + "|" + entry.Culture + "|" + entry.Translation + "|" +
               entry.Comment + "\n";
    }

    if (!TEFileSystem::WriteAllText(path, out))
    {
        TE_CORE_ERROR("TEStringTable: Failed to open file for writing: {0}", path);
        return false;
    }

    return true;
}

void TEStringTable::CreateDefaultOnDisk(const TEString &path)
{
    TEStringTable table(path.GetStem());
    table.SaveToFile(path);
}

TEArray<TEString> TEStringTable::GetRowNames() const
{
    TEArray<TEString> names;
    for (const auto &entry : m_Entries)
    {
        if (!names.Contains(entry.Key))
            names.Add(entry.Key);
    }
    return names;
}

bool TEStringTable::ContainsRow(const TEString &rowName) const
{
    for (const auto &entry : m_Entries)
    {
        if (entry.Key == rowName)
            return true;
    }
    return false;
}

bool TEStringTable::RemoveRow(const TEString &rowName)
{
    size_t prevSize = m_Entries.Num();
    for (int i = (int)m_Entries.Num() - 1; i >= 0; --i)
    {
        if (m_Entries[i].Key == rowName)
        {
            m_Entries.RemoveAt(i);
        }
    }
    if (m_Entries.Num() != prevSize)
    {
        SyncToLocalizationManager();
        return true;
    }
    return false;
}

void TEStringTable::ClearRows()
{
    m_Entries.Clear();
    SyncToLocalizationManager();
}

void TEStringTable::SetEntry(const TEString &ns, const TEString &key, const TEString &culture,
                             const TEString &translation, const TEString &comment)
{
    for (auto &entry : m_Entries)
    {
        if (entry.Namespace == ns && entry.Key == key && entry.Culture == culture)
        {
            entry.Translation = translation;
            entry.Comment = comment;
            SyncToLocalizationManager();
            return;
        }
    }

    StringTableEntry newEntry;
    newEntry.Namespace = ns;
    newEntry.Key = key;
    newEntry.Culture = culture;
    newEntry.Translation = translation;
    newEntry.Comment = comment;
    m_Entries.Add(newEntry);

    SyncToLocalizationManager();
}

TEString TEStringTable::GetEntry(const TEString &ns, const TEString &key, const TEString &culture) const
{
    for (const auto &entry : m_Entries)
    {
        if (entry.Namespace == ns && entry.Key == key && entry.Culture == culture)
        {
            return entry.Translation;
        }
    }
    return "";
}

bool TEStringTable::RemoveEntry(const TEString &ns, const TEString &key, const TEString &culture)
{
    for (size_t i = 0; i < m_Entries.Num(); ++i)
    {
        if (m_Entries[i].Namespace == ns && m_Entries[i].Key == key && m_Entries[i].Culture == culture)
        {
            m_Entries.RemoveAt(i);
            SyncToLocalizationManager();
            return true;
        }
    }
    return false;
}

void TEStringTable::SyncToLocalizationManager()
{
    // Implementation reserved for localization manager integration
}

bool TEStringTable::ExportToCSV(const TEString &csvPath) const
{
    TEString out = "Namespace,Key,Culture,Translation,Comment\n";
    for (const auto &e : m_Entries)
    {
        out += e.Namespace + "," + e.Key + "," + e.Culture + "," + e.Translation + "," + e.Comment + "\n";
    }

    return TEFileSystem::WriteAllText(csvPath, out);
}

bool TEStringTable::ImportFromCSV(const TEString &csvPath)
{
    if (!TEFileSystem::Exists(csvPath))
        return false;

    m_Entries.Clear();
    bool isFirstLine = true;

    TEFileSystem::ForEachLine(csvPath,
                              [this, &isFirstLine](const TEString &line)
                              {
                                  if (isFirstLine)
                                  {
                                      isFirstLine = false;
                                      return true; // Skip CSV header
                                  }

                                  auto parts = line.Split(",");
                                  if (parts.size() >= 4)
                                  {
                                      TEString comment = (parts.size() > 4) ? parts[4] : "";
                                      SetEntry(parts[0], parts[1], parts[2], parts[3], comment);
                                  }
                                  return true;
                              });

    SyncToLocalizationManager();
    return true;
}

bool TEStringTable::ImportFromSource(const TEString &sourceFilePath, const AssetImportConfig &config,
                                     const TEString &destinationAssetPath)
{
    m_Name = destinationAssetPath.GetStem();
    if (!ImportFromCSV(sourceFilePath))
    {
        return false;
    }
    return SaveToFile(destinationAssetPath);
}

static AssetTypeDescriptor MakeStringTableAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "StringTable";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<TEStringTable>>();
    desc.SupportedImportExts = {".csv"};
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/StringTableIcon.png";
    desc.DefaultHoverDescription = "TimeEngine multi-culture localization string table";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto table = CreateRef<TEStringTable>();
        if (!table->LoadFromFile(path))
            return false;
        w.SetPayloadRef<TEStringTable>(h, table);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto table = w.GetPayloadRef<TEStringTable>(h);
        return table && table->SaveToFile(path);
    };
    desc.ImportFn = [](AssetWorld &, const TEString &srcPath, const AssetImportConfig &config,
                       const TEString &dstPath) -> bool
    {
        TEStringTable table;
        return table.ImportFromSource(srcPath, config, dstPath);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcTable = w.GetPayloadRef<TEStringTable>(src);
        if (!srcTable)
            return false;
        auto copy = CreateRef<TEStringTable>(srcTable->GetName(), srcTable->GetDefaultCulture());
        copy->GetAllEntries() = srcTable->GetAllEntries();
        w.SetPayloadRef<TEStringTable>(dst, copy);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto table = CreateRef<TEStringTable>(name.IsEmpty() ? "NewStringTable" : name);
        w.SetPayloadRef<TEStringTable>(h, table);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        TEStringTable::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(StringTable, MakeStringTableAssetDescriptor())
