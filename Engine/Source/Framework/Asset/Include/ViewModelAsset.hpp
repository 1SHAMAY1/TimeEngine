#pragma once

#include "Asset.hpp"
#include "DataAsset.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/SmartPointers.hpp"

class TEViewModel;

struct ViewModelFieldDef
{
    TEString Name = "NewField";
    DataPropertyValue Value;
    TEString ComputedExpr = ""; // Optional TScript/expression description
};

/**
 * Designer-authored reusable ViewModel Asset (.tevm).
 * Holds typed fields (DataPropertyValue — all engine types, structs, enums, asset refs)
 * that can be attached to 1 or many .teui assets without writing C++.
 */
TE_CLASS()
class TE_API ViewModelAsset : public Asset
{
public:
    GENERATED_BODY(ViewModelAsset)

    ViewModelAsset();
    ViewModelAsset(const TEString &name);
    virtual ~ViewModelAsset() override = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".tevm"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Data/DataAssetIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    TEArray<ViewModelFieldDef> &GetFieldsMutable() { return m_Fields; }
    const TEArray<ViewModelFieldDef> &GetFields() const { return m_Fields; }
    void AddField(const ViewModelFieldDef &field) { m_Fields.Add(field); }
    void ClearFields() { m_Fields.Clear(); }

    /**
     * Instantiates a live TEViewModel seeded with all default field values from this .tevm asset.
     */
    TERef<TEViewModel> CreateRuntimeViewModel() const;

    static TERef<TEViewModel> CreateFromPath(const TEString &assetPath);

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewViewModel";
    TEString m_AssetTypeName = "ViewModelAsset";
    TEString m_Description = "TimeEngine Reusable MVVM ViewModel Asset (.tevm)";
    TEArray<ViewModelFieldDef> m_Fields;
};
