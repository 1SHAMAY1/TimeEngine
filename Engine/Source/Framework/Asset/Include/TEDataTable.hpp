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
    TEDataTable(const TEString &name, const TEString &rowDataTypeName = "DataAsset");
    virtual ~TEDataTable() = default;

    // Asset Overrides
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".tedatatable"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Data/DataTableIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    virtual TEArray<TEString> GetSupportedImportExtensions() const override { return {".csv"}; }
    virtual bool ImportFromSource(const TEString &sourceFilePath, const struct AssetImportConfig &config,
                                  const TEString &destinationAssetPath) override;

    virtual size_t GetRowCount() const override { return m_RowOrder.size(); }
    virtual TEArray<TEString> GetRowNames() const override { return m_RowOrder; }
    virtual bool ContainsRow(const TEString &rowName) const override;
    virtual bool RemoveRow(const TEString &rowName) override;
    virtual void ClearRows() override;

    virtual bool ExportToCSV(const TEString &csvPath) const override;
    virtual bool ImportFromCSV(const TEString &csvPath) override;

    // Row Operations
    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }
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
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewDataTable";
    TEString m_AssetTypeName = "DataTable";
    TEString m_RowDataTypeName = "DataAsset";
    TEString m_Description = "TimeEngine structured data table of DataAsset rows";

    TEArray<TEString> m_RowOrder;
    TEMap<TEString, TERef<DataAsset>> m_Rows;
};
