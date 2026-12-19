#pragma once

#include "Asset/PCGGraphAsset.hpp"
#include "Core/PCGPointData.hpp"
#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "GameplayUtils.hpp"

enum class EPCGVarType
{
    Float = 0,
    Int,
    Bool,
    String
};

struct PCGExportVar
{
    TEString Name;
    EPCGVarType Type = EPCGVarType::Float;
    float FloatVal = 0.0f;
    int IntVal = 0;
    bool BoolVal = false;
    TEString StringVal;
};

struct PCGRegionDef
{
    TEString Name;
    float MinX = -25.0f;
    float MinY = -25.0f;
    float MaxX = 25.0f;
    float MaxY = 25.0f;
};

struct PCGBiomeDef
{
    TEString Name;
    float MinVal = 0.0f;
    float MaxVal = 1.0f;
    TEColor Color = TEColor(0.25f, 0.85f, 0.55f, 1.0f);
};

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
    void PopulateDefaultVars();
    void ExecutePipelineFromScript(const TEString &script);
    float ResolveNumericExpr(const TEString &expr, float fallback = 0.0f) const;
    TEString ResolveStringExpr(const TEString &expr) const;
    bool BakePoints(const TEString &assetPath) const;

    PCGPointDataRef m_PreviewPoints;
    TEString m_RuleName = "Sample_PCG";
    TEString m_CachedGenerateBody;
    TEArray<PCGExportVar> m_Vars;
    TEArray<PCGRegionDef> m_Regions;
    TEArray<PCGBiomeDef> m_Biomes;
    TEString m_NewVarName = "NewParam";
    int m_NewVarTypeIdx = 0;
    float m_PreviewBoundsW = 100.0f;
    float m_PreviewBoundsH = 100.0f;
    size_t m_LastBakedCount = 0;
};
