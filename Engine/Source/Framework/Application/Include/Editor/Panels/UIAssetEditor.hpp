#pragma once

#include "DualViewAssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/SmartPointers.hpp"

class UIAsset;

class TE_API UIAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~UIAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "UIAsset"; }
    virtual TEString GetAssetCategory() const override { return "UI"; }
    virtual TEString GetAssetDescription() const override { return "ECS-driven UI layout and widget asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual TEString GetReflectedClassName() const override { return "UIAsset"; }
    virtual void *GetClassDefaultsData(EditorTab &tab) override;
    virtual AssetComponentContainer *GetAssetComponentContainer(EditorTab &tab) override;
    virtual bool UsesMultiPaneLayout() const override { return true; }
    virtual bool UsesECSTree() const override { return true; }
    virtual bool HasPreview() const override { return true; }
    virtual bool IsComponentAllowedInHierarchy(const ComponentMetadata &meta) const override;

    virtual void OnDrawMiddleBottom(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawInspector(EditorTab &tab, DualViewTabState &state) override;
    virtual bool LoadSource(EditorTab &tab, TEString &outSource) override;
    virtual bool SaveSource(EditorTab &tab, const TEString &source) override;

private:
    TERef<UIAsset> GetOrLoadAsset(EditorTab &tab);

    TEMap<TEString, TERef<UIAsset>> m_LoadedAssets;
    TEVector2 m_PreviewResolution = TEVector2(1920.0f, 1080.0f);
    TEString m_NewBindingTarget = "";
    TEString m_NewBindingSource = "";
    int32 m_NewBindingOp = 0;
    TEString m_NewBindingFormatParam = "{0}";
    float32 m_NewBindingParamA = 100.0f;
    float32 m_NewBindingParamB = 0.0f;
};
