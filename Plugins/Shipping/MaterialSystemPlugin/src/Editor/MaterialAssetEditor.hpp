#pragma once

#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "Editor/MaterialPreviewViewport.hpp"

enum class EMaterialParamType
{
    Scalar = 0,
    Vector,
    Color,
    Texture
};

struct MaterialExportParam
{
    TEString Name;
    EMaterialParamType Type = EMaterialParamType::Scalar;
    float ScalarValue = 0.0f;
    TEVector4 VectorValue = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
    TEColor ColorValue = TEColor::White();
    TEString TexturePath;
};

class MaterialAssetEditor : public DualViewAssetEditor
{
public:
    MaterialAssetEditor();
    virtual ~MaterialAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MaterialAsset"; }
    virtual TEString GetAssetExtension() const override { return ".tematerial"; }
    virtual TEString GetAssetCategory() const override { return "Rendering"; }
    virtual TEString GetAssetDescription() const override { return "TScript-driven AAA 2D & PBR material asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    void PopulateDefaultParams();
    float GetScalarParam(const TEString &name, float fallback) const;
    TEColor GetColorParam(const TEString &name, const TEColor &fallback) const;
    TEString GetTextureParam(const TEString &name) const;
    void SetScalarParam(const TEString &name, float val);
    void SetColorParam(const TEString &name, const TEColor &val);
    void SetTextureParam(const TEString &name, const TEString &path);

    MaterialPreviewViewport m_PreviewViewport;
    TEString m_MaterialName = "Sample_MaterialAsset";
    TEString m_ShaderModel = "DefaultPBR";
    TEColor m_BaseColor = TEColor(0.35f, 0.72f, 1.0f, 1.0f);
    TEColor m_EmissiveColor = TEColor(0.0f, 0.0f, 0.0f, 1.0f);
    float m_Roughness = 0.35f;
    float m_Metallic = 0.25f;
    float m_NormalScale = 1.0f;
    TEArray<MaterialExportParam> m_Params;
    TEString m_NewParamName = "NewParam";
    int m_NewParamTypeIdx = 0;
    int m_QualityTier = 2; // 0 = Low (Potato), 1 = Medium, 2 = High
    bool m_LightTester = true;
    float m_LightIntensity = 1.2f;
    float m_LightAngle = 0.7f;
};
