#pragma once

#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "Editor/MaterialPreviewViewport.hpp"

class MaterialAssetEditor : public DualViewAssetEditor
{
public:
    MaterialAssetEditor();
    virtual ~MaterialAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MaterialAsset"; }
    virtual TEString GetAssetExtension() const override { return ".tematerial"; }
    virtual TEString GetAssetCategory() const override { return "Rendering"; }
    virtual TEString GetAssetDescription() const override { return "PBR shader & surface material definition"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    MaterialPreviewViewport m_PreviewViewport;
    TEString m_MaterialName = "Material";
    TEColor m_BaseColor = TEColor(1.0f, 1.0f, 1.0f, 1.0f);
    float m_Roughness = 0.5f;
    float m_Metallic = 0.0f;
    float m_NormalScale = 1.0f;
};
