#pragma once

#include "AssetEditor.hpp"

class TE_API UserStructAssetEditor : public AssetEditor
{
public:
    virtual ~UserStructAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "UserStruct"; }
    virtual TEString GetAssetExtension() const override { return ".testruct"; }
    virtual TEString GetAssetCategory() const override { return "Data"; }
    virtual TEString GetAssetDescription() const override { return "User-defined reflected struct asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "UserStruct: " + name + "\nFieldCount: 0\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};
