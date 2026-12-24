#pragma once
#include "DataAssetEditor.hpp"
#include "InputMappingContext.hpp"

class TE_API InputMappingContextAssetEditor : public DataAssetEditor
{
public:
    virtual ~InputMappingContextAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "InputMappingContext"; }
    virtual TEString GetAssetCategory() const override { return "Input"; }
    virtual TEString GetAssetDescription() const override { return "Action and axis keybindings context"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "InputMappingContext: " + name + "\nMappingCount: 0\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    int m_ListeningIndex = -1; // -1 if not detecting key, index of mapping being listened to
};
