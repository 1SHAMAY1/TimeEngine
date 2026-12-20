#pragma once

#include "AssetEditor.hpp"

class TE_API UserEnumAssetEditor : public AssetEditor
{
public:
    virtual ~UserEnumAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "UserEnum"; }
    virtual TEString GetAssetExtension() const override { return ".teenum"; }
    virtual TEString GetAssetCategory() const override { return "Data"; }
    virtual TEString GetAssetDescription() const override { return "User-defined reflected enum asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "UserEnum: " + name + "\nEntryCount: 0\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};
