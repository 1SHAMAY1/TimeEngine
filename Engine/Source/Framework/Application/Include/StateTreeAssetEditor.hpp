#pragma once

#include "DataAssetEditor.hpp"

class TE_API StateTreeAssetEditor : public DataAssetEditor
{
public:
    virtual ~StateTreeAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "StateTreeAsset"; }
    virtual TEString GetAssetCategory() const override { return "AI"; }
    virtual TEString GetAssetDescription() const override { return "Hierarchical StateTree behavior asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "StateTree: " + name + "\nType: StateTree\nPropertyCount: 0\n";
    }
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual bool HasCustomPanel() const override { return true; }
    virtual void OnDrawCustomPanel(EditorTab &tab) override;
};
