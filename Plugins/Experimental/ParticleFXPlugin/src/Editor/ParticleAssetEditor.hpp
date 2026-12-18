#pragma once

#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"

class ParticleAssetEditor : public DualViewAssetEditor
{
public:
    ParticleAssetEditor();
    virtual ~ParticleAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ParticleSystemAsset"; }
    virtual TEString GetAssetExtension() const override { return ".teparticle"; }
    virtual TEString GetAssetCategory() const override { return "VFX"; }
    virtual TEString GetAssetDescription() const override { return "Modular particle emission and simulation asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;
};
