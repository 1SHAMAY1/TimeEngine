#pragma once

#include "DataAssetEditor.hpp"

class ViewModelAssetEditor : public DataAssetEditor
{
public:
    virtual ~ViewModelAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ViewModel"; }
    virtual TEString GetAssetCategory() const override { return "UI"; }
    virtual TEString GetAssetDescription() const override
    {
        return "UI ViewModel data-binding asset (.teasset)";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
};
