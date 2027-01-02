#pragma once

#include "TETable.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"

struct StringTableEntry
{
    TEString Namespace;
    TEString Key;
    TEString Culture;
    TEString Translation;
    TEString Comment;
};

TE_CLASS()
class TE_API TEStringTable : public TETable
{
public:
    GENERATED_BODY(TEStringTable)

    TEStringTable();
    explicit TEStringTable(const TEString &name, const TEString &defaultCulture = "en-US");
    virtual ~TEStringTable() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual bool LoadFromFile(const TEString &path);
    virtual bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

    virtual bool ImportFromSource(const TEString &sourceFilePath, const struct AssetImportConfig &config,
                                  const TEString &destinationAssetPath);

    // TETable Overrides
    virtual size_t GetRowCount() const override { return m_Entries.Num(); }
    virtual TEArray<TEString> GetRowNames() const override;
    virtual bool ContainsRow(const TEString &rowName) const override;
    virtual bool RemoveRow(const TEString &rowName) override;
    virtual void ClearRows() override;

    virtual bool ExportToCSV(const TEString &csvPath) const override;
    virtual bool ImportFromCSV(const TEString &csvPath) override;

    // String Table Operations
    void SetDefaultCulture(const TEString &culture) { m_DefaultCulture = culture; }
    const TEString &GetDefaultCulture() const { return m_DefaultCulture; }

    void SetEntry(const TEString &ns, const TEString &key, const TEString &culture, const TEString &translation,
                  const TEString &comment = "");
    TEString GetEntry(const TEString &ns, const TEString &key, const TEString &culture) const;
    bool RemoveEntry(const TEString &ns, const TEString &key, const TEString &culture);

    const TEArray<StringTableEntry> &GetAllEntries() const { return m_Entries; }
    TEArray<StringTableEntry> &GetAllEntries() { return m_Entries; }

    /// Syncs all entries in this string table into TELocalizationManager
    void SyncToLocalizationManager();

protected:
    TEString m_Name = "NewStringTable";
    TEString m_DefaultCulture = "en-US";

    TEArray<StringTableEntry> m_Entries;
};
