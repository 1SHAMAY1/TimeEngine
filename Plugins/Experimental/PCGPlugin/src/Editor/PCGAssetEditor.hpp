#pragma once

#include "Asset/PCGGraphAsset.hpp"
#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "GameplayUtils.hpp"

class PCGAssetEditor : public DualViewAssetEditor
{
public:
    PCGAssetEditor();
    virtual ~PCGAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "PCG"; }
    virtual TEString GetAssetExtension() const override { return ".tepcg"; }
    virtual TEString GetAssetCategory() const override { return "Procedural"; }
    virtual TEString GetAssetDescription() const override { return "Procedural content generation rules"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    bool m_PaletteRegistered = false;
    size_t m_LastGeneratedPointCount = 0;
};
