#pragma once

#include "AssetEditorRegistry.hpp"
#include "DualViewAssetEditor.hpp"

class TE_API MovementModeAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~MovementModeAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "MovementMode"; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override { return "TScript-driven movement mode asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "// MovementMode - " + name + "\nclass " + name +
               " : TComponent\n\nvar MaxSpeed = 300.0\nvar Acceleration = 1200.0\n\non_ready() {\n}\n\non_update(dt) "
               "{\n}\n";
    }
};

TE_REGISTER_ASSET_EDITOR(MovementModeAssetEditor);
