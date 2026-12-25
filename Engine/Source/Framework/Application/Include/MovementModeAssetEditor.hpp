#pragma once

#include "DualViewAssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MovementMode.hpp"

class TE_API MovementModeAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~MovementModeAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "MovementMode"; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override { return "TScript-driven movement mode asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual TEString GetReflectedClassName() const override { return "MovementMode"; }
    virtual TEString GetDefaultParentClassName() const override { return "MovementMode"; }
    virtual Asset *GetClassDefaultsAsset(EditorTab &tab) override;
    virtual bool UsesMultiPaneLayout() const override { return true; }
    virtual bool UsesECSTree() const override { return false; }
    virtual bool HasPreview() const override { return false; }
    virtual bool AllowClassDeclInCode() const override { return false; }
    virtual bool AllowTopLevelVarInCode() const override { return false; }

    virtual bool LoadSource(EditorTab &tab, TEString &outSource) override;
    virtual bool SaveSource(EditorTab &tab, const TEString &source) override;
    virtual void OnInitPreviewScene(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnInitVariables(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnVariablesChanged(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    TERef<MovementMode> GetOrCreateAsset(EditorTab &tab);
    TEMap<TEString, TERef<MovementMode>> m_Assets;
};
