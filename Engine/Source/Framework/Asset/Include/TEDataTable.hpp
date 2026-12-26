#pragma once

#include "DataAsset.hpp"
#include "TETable.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS()
class TE_API TEDataTable : public TETable
{
public:
    GENERATED_BODY(TEDataTable)

    TEDataTable();
    explicit TEDataTable(const TEString &name, const TEString &rowDataTypeName = "DataAsset");
    virtual ~TEDataTable() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual bool LoadFromFile(const TEString &path);
    virtual bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

    virtual bool ImportFromSource(const TEString &sourceFilePath, const struct AssetImportConfig &config,
                                  const TEString &destinationAssetPath);

    virtual size_t GetRowCount() const override { return m_RowOrder.size(); }
    virtual TEArray<TEString> GetRowNames() const override { return m_RowOrder; }
    virtual bool ContainsRow(const TEString &rowName) const override;
    virtual bool RemoveRow(const TEString &rowName) override;
    virtual void ClearRows() override;

    virtual bool ExportToCSV(const TEString &csvPath) const override;
    virtual bool ImportFromCSV(const TEString &csvPath) override;

    // Row Operations
    void SetRowDataTypeName(const TEString &name) { m_RowDataTypeName = name; }
    const TEString &GetRowDataTypeName() const { return m_RowDataTypeName; }

    void AddRow(const TEString &rowName, const TERef<DataAsset> &rowData);
    TERef<DataAsset> GetRow(const TEString &rowName) const;
    bool TryGetRow(const TEString &rowName, TERef<DataAsset> &outRow) const;
    bool TryGetRowProperty(const TEString &rowName, const TEString &propName, DataPropertyValue &outValue) const;
    void ForEachRow(const TEFunction<bool(const TEString &, const TERef<DataAsset> &)> &callback) const;

    // Runtime Schema Validation & Struct Reading
    void ApplyRowSchema(DataAsset &row) const;
    void SyncAllRowsToSchema();
    bool ReadRowIntoStruct(const TEString &rowName, void *outStruct) const;

    template <typename T> bool ReadRowAsStruct(const TEString &rowName, T &outStruct) const
    {
        return ReadRowIntoStruct(rowName, &outStruct);
    }

    template <typename T> TERef<T> GetRowAs(const TEString &rowName) const
    {
        static_assert(TEIsBaseOf<DataAsset, T>::Value, "T must inherit from DataAsset");
        auto row = GetRow(rowName);
        if (row)
            return DynamicCastRef<T>(row);
        return nullptr;
    }

    const TEMap<TEString, TERef<DataAsset>> &GetAllRows() const { return m_Rows; }
    TEMap<TEString, TERef<DataAsset>> &GetAllRows() { return m_Rows; }

protected:
    TEString m_Name = "NewDataTable";
    TEString m_RowDataTypeName = "DataAsset";

    TEArray<TEString> m_RowOrder;
    TEMap<TEString, TERef<DataAsset>> m_Rows;
};
