#pragma once

#include "DataAssetEditor.hpp"
#include "DualViewAssetEditor.hpp"
#include "PCGAsset.hpp"

// ============================================================================
// PCGPlugin — Studio Asset Editors (PCGAsset, PCGModule, PCGParamCollection)
// ============================================================================

class PCGAssetEditor : public DualViewAssetEditor
{
public:
    TEString GetAssetType() const override { return "PCGAsset"; }
    TEString CreateDefaultTemplate(const TEString &assetName) const override;

protected:
    bool HasPreview() const override { return true; }
    void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    void OnDrawInspector(EditorTab &tab, DualViewTabState &state) override;
    void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    PCGAsset m_Asset;
    bool m_HasGenerated = false;
};

class PCGModuleAssetEditor : public DualViewAssetEditor
{
public:
    TEString GetAssetType() const override { return "PCGModule"; }
    TEString CreateDefaultTemplate(const TEString &assetName) const override;

protected:
    void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    int32 m_CategoryIdx = 0;
};

class PCGParamCollectionAssetEditor : public DataAssetEditor
{
public:
    TEString GetAssetType() const override { return "PCGParamCollection"; }
    TEString CreateDefaultTemplate(const TEString &assetName) const override;
};
