#pragma once

#include "DualViewAssetEditor.hpp"

class TE_API TScriptAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~TScriptAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "TScript"; }
    virtual TEString GetAssetCategory() const override { return "Scripting"; }
    virtual TEString GetAssetDescription() const override { return "TScript gameplay script asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual TEString GetReflectedClassName() const override { return "TComponent"; }
    virtual TEString GetDefaultParentClassName() const override { return "TComponent"; }
    virtual bool UsesMultiPaneLayout() const override { return true; }
    virtual bool UsesECSTree() const override { return false; }
    virtual bool HasPreview() const override { return false; }
    virtual bool AllowClassDeclInCode() const override { return false; }
    virtual bool AllowTopLevelVarInCode() const override { return false; }

    virtual void OnInitVariables(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;
};
