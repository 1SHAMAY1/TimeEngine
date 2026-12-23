#pragma once

#include "AssetEditor.hpp"

class TE_API DataAssetEditor : public AssetEditor
{
public:
    virtual ~DataAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "DataAsset"; }
    virtual TEString GetAssetCategory() const override { return "Data"; }
    virtual TEString GetAssetDescription() const override { return "Generic typed property data asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "DataAsset: " + name + "\nType: DataAsset\nPropertyCount: 0\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    // Optional domain-specific extension hooks for data/domain subclasses
    virtual bool HasCustomPanel() const { return false; }
    virtual void OnDrawCustomPanel(EditorTab &tab) {}
    virtual bool HasPreview() const { return false; }
    virtual void OnDrawPreview(EditorTab &tab) {}
    virtual void PopulateDefaultProperties(class DataAsset &asset) const;
};
