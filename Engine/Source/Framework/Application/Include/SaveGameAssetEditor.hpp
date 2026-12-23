#pragma once

#include "DataAssetEditor.hpp"

class TE_API SaveGameAssetEditor : public DataAssetEditor
{
public:
    virtual ~SaveGameAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "SaveGame"; }
    virtual TEString GetAssetCategory() const override { return "Data"; }
    virtual TEString GetAssetDescription() const override { return "Typed SaveGame data asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "SaveGame: " + name + "\nType: SaveGame\nPropertyCount: 0\n";
    }
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void PopulateDefaultProperties(class DataAsset &asset) const override;
};
